#include "Weapons/GunStand.h"
#include "Weapons/GunBase.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AGunStand::AGunStand()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Table = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Table"));
	Table->SetupAttachment(GetRootComponent());
	Table->SetStaticMesh(CubeFinder.Object);
	Table->SetMaterial(0, MatFinder.Object);
	// 幅60cm × 奥行き35cm × 高さ95cm。原点は床
	Table->SetRelativeScale3D(FVector(0.35f, 0.6f, 0.95f));
	Table->SetRelativeLocation(FVector(0.f, 0.f, 47.5f));
	Table->SetCollisionProfileName(TEXT("BlockAll"));
	// 銃の射線は通す
	Table->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);

	GunPoint = CreateDefaultSubobject<USceneComponent>(TEXT("GunPoint"));
	GunPoint->SetupAttachment(GetRootComponent());
	// 利き手(右)の銃は右寄り、もう1丁は左寄りに置く
	GunPoint->SetRelativeLocationAndRotation(FVector(0.f, 12.f, 103.f), FRotator(0.f, 0.f, 90.f));
	SecondGunPoint = CreateDefaultSubobject<USceneComponent>(TEXT("SecondGunPoint"));
	SecondGunPoint->SetupAttachment(GetRootComponent());
	SecondGunPoint->SetRelativeLocationAndRotation(FVector(0.f, -16.f, 103.f), FRotator(0.f, 0.f, 90.f));

	GunClass = AGunBase::StaticClass();
}

void AGunStand::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* Mid = Table->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), TableColor);
	}
	Gun = SpawnGun(GunClass, GunPoint);
	SecondGun = SpawnGun(SecondGunClass, SecondGunPoint);
}

AGunBase* AGunStand::SpawnGun(TSubclassOf<AGunBase> Class, USceneComponent* Point)
{
	if (!Class)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AGunBase* NewGun = GetWorld()->SpawnActor<AGunBase>(Class, Point->GetComponentTransform(), Params);
	if (NewGun)
	{
		NewGun->SetHomeTransform(Point->GetComponentTransform());
	}
	return NewGun;
}
