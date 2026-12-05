#include "Weapons/Casing.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ACasing::ACasing()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Mesh->SetStaticMesh(CylinderFinder.Object);
	Mesh->SetMaterial(0, MatFinder.Object);
	Mesh->CastShadow = false;

	// 床や壁にだけ当たる。射線(Visibility)、プレイヤー、敵弾には関わらない
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Mesh->SetCollisionObjectType(ECC_PhysicsBody);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
	Mesh->SetGenerateOverlapEvents(false);
	Mesh->BodyInstance.bUseCCD = true;   // 小さくて速いので床を抜けないようにする
	Mesh->SetSimulatePhysics(false);
}

void ACasing::BeginPlay()
{
	Super::BeginPlay();
	// BasicShapes の Cylinder は直径 100cm、高さ 100cm で Z 向き。銃の座標で X 向きに寝かせて使う
	Mesh->SetWorldScale3D(FVector(SizeCm.X / 100.f, SizeCm.X / 100.f, SizeCm.Y / 100.f));
	if (UMaterialInstanceDynamic* Mid = Mesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
	}
	Deactivate();
}

void ACasing::Launch(const FTransform& Start, const FVector& Velocity, const FVector& AngularVelocityDeg)
{
	Mesh->SetSimulatePhysics(false);
	SetActorLocationAndRotation(Start.GetLocation(), (Start.GetRotation() * FRotator(90.f, 0.f, 0.f).Quaternion()), false, nullptr, ETeleportType::TeleportPhysics);
	SetActorHiddenInGame(false);
	Mesh->SetSimulatePhysics(true);
	Mesh->SetPhysicsLinearVelocity(Velocity);
	Mesh->SetPhysicsAngularVelocityInDegrees(AngularVelocityDeg);
	GetWorldTimerManager().SetTimer(LifeTimer, this, &ACasing::Deactivate, LifeTime, false);
}

void ACasing::Deactivate()
{
	GetWorldTimerManager().ClearTimer(LifeTimer);
	Mesh->SetSimulatePhysics(false);
	SetActorHiddenInGame(true);
}
