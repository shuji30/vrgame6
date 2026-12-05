#include "Enemies/EnemyProjectile.h"
#include "Core/VRShooterPawn.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AEnemyProjectile::AEnemyProjectile()
{
	PrimaryActorTick.bCanEverTick = false;

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	SetRootComponent(Collision);
	Collision->InitSphereRadius(6.f);
	// プレイヤーの頭と、床や壁(WorldStatic)にだけ反応する。銃の射線は通す
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionResponseToAllChannels(ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Collision->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Overlap);
	Collision->SetGenerateOverlapEvents(true);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Collision);
	Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Mesh->CastShadow = false;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Mesh->SetStaticMesh(SphereFinder.Object);
	Mesh->SetMaterial(0, MatFinder.Object);
	Mesh->SetRelativeScale3D(FVector(0.12f));

	Movement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("Movement"));
	Movement->SetUpdatedComponent(Collision);
	Movement->ProjectileGravityScale = 0.f;
	Movement->bRotationFollowsVelocity = true;
	Movement->bAutoActivate = false;
	Movement->InitialSpeed = 0.f;
}

void AEnemyProjectile::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* Mid = Mesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), Color);
	}
	Collision->OnComponentBeginOverlap.AddDynamic(this, &AEnemyProjectile::HandleOverlap);
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

void AEnemyProjectile::Launch(const FVector& Start, const FVector& Direction, float Speed, float InDamage)
{
	Damage = InDamage;
	bActive = true;
	SetActorLocationAndRotation(Start, Direction.Rotation());
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	Movement->SetUpdatedComponent(Collision);
	Movement->Velocity = Direction * Speed;
	Movement->Activate(true);
	GetWorldTimerManager().SetTimer(LifeTimer, this, &AEnemyProjectile::Deactivate, MaxLifeTime, false);
}

void AEnemyProjectile::Deactivate()
{
	if (!bActive)
	{
		return;
	}
	bActive = false;
	GetWorldTimerManager().ClearTimer(LifeTimer);
	Movement->StopMovementImmediately();
	Movement->Deactivate();
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

void AEnemyProjectile::HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
	int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!bActive || OtherActor == this)
	{
		return;
	}
	if (AVRShooterPawn* Player = Cast<AVRShooterPawn>(OtherActor))
	{
		Player->ApplyPlayerDamage(Damage);
	}
	Deactivate();
}
