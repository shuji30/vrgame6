#include "Enemies/DroneEnemy.h"
#include "Enemies/EnemyParts.h"
#include "Enemies/EnemySpawner.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ADroneEnemy::ADroneEnemy()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// 幅60cmの平たい胴体、左右の回転翼、正面のセンサー
	Body = EnemyParts::Make(this, TEXT("Body"), Root, SphereFinder.Object, MatFinder.Object, FVector(45.f, 60.f, 22.f), FVector::ZeroVector, FRotator::ZeroRotator, true);
	LeftRotor = EnemyParts::Make(this, TEXT("LeftRotor"), Root, CylinderFinder.Object, MatFinder.Object, FVector(28.f, 28.f, 3.f), FVector(0.f, -38.f, 8.f), FRotator::ZeroRotator, true);
	RightRotor = EnemyParts::Make(this, TEXT("RightRotor"), Root, CylinderFinder.Object, MatFinder.Object, FVector(28.f, 28.f, 3.f), FVector(0.f, 38.f, 8.f), FRotator::ZeroRotator, true);
	Sensor = EnemyParts::Make(this, TEXT("Sensor"), Root, SphereFinder.Object, MatFinder.Object, FVector(14.f, 14.f, 14.f), FVector(20.f, 0.f, 0.f), FRotator::ZeroRotator, true);

	// 設計書 4章: 体力50、基礎点200。弾は秒速5〜8m
	DefaultStats.MaxHealth = 50.f;
	DefaultStats.BaseScore = 200;
	DefaultStats.MoveSpeed = 300.f;
	DefaultStats.AttackInterval = 3.f;
	DefaultStats.AttackIntervalRandom = 1.f;
	DefaultStats.AttackWarningTime = 2.f;
	DefaultStats.ProjectileSpeed = 650.f;
	DefaultStats.ProjectileDamage = 10.f;

	RingStartRadius = 110.f;
	RingEndRadius = 45.f;
}

void ADroneEnemy::BeginPlay()
{
	Super::BeginPlay();
	BodyMaterials.Reset();
	BodyBaseColors.Reset();
	auto Add = [this](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		BodyMaterials.Add(Part->CreateAndSetMaterialInstanceDynamic(0));
		BodyBaseColors.Add(Color);
	};
	Add(Body, BodyColor);
	Add(LeftRotor, RotorColor);
	Add(RightRotor, RotorColor);
	Add(Sensor, SensorColor);
	RestoreColor();
}

void ADroneEnemy::ActivateEnemy(const FEnemyActivation& Activation)
{
	GetWorldTimerManager().ClearTimer(FirstAttackTimer);
	bMoving = !Activation.SpawnLocation.Equals(Activation.HoldLocation, ArriveTolerance);
	Super::ActivateEnemy(Activation);
	if (!bMoving)
	{
		GetWorldTimerManager().SetTimer(FirstAttackTimer, this, &ADroneEnemy::ScheduleNextAttack, FirstAttackDelay, false);
	}
}

bool ADroneEnemy::IsWeakpointHit(const FShotHitInfo& Hit) const
{
	return Hit.HitComponent == Sensor;
}

bool ADroneEnemy::UpdateMovement(float DeltaSeconds)
{
	if (!bMoving)
	{
		return false;
	}
	const FVector Current = GetActorLocation();
	const FVector Target = CurrentActivation.HoldLocation;
	const FVector Next = FMath::VInterpConstantTo(Current, Target, DeltaSeconds, GetStats().MoveSpeed);
	SetActorLocation(Next);

	const FVector ToPlayer = GetPlayerHeadLocation() - Next;
	SetActorRotation(FRotator(0.f, ToPlayer.Rotation().Yaw, 0.f));

	if (FVector::Dist(Next, Target) <= ArriveTolerance)
	{
		bMoving = false;
		GetWorldTimerManager().SetTimer(FirstAttackTimer, this, &ADroneEnemy::ScheduleNextAttack, FirstAttackDelay, false);
		return false;
	}
	return true;
}

void ADroneEnemy::PerformAttack()
{
	AEnemySpawner* Spawner = CurrentActivation.Spawner.Get();
	if (!Spawner)
	{
		return;
	}
	const FVector Start = Sensor->GetComponentLocation();
	const FVector Direction = (GetPlayerHeadLocation() - Start).GetSafeNormal();
	Spawner->FireProjectile(Start, Direction, GetStats().ProjectileSpeed, GetStats().ProjectileDamage);
}
