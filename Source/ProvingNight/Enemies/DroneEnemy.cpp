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
	GetWorldTimerManager().ClearTimer(BurstTimer);
	BurstRemaining = 0;
	bMoving = !Activation.SpawnLocation.Equals(Activation.HoldLocation, ArriveTolerance);

	// 接近の道筋: 出現位置から停止位置まで、横と上にふくらむ弧を描く
	ApproachStart = Activation.SpawnLocation;
	const FVector Path = Activation.HoldLocation - Activation.SpawnLocation;
	ApproachSide = FVector::CrossProduct(Path.GetSafeNormal(), FVector::UpVector).GetSafeNormal() * (FMath::RandBool() ? 1.f : -1.f);
	ApproachDuration = FMath::Max(0.1f, static_cast<float>(Path.Size()) / FMath::Max(1.f, GetStats().MoveSpeed));
	HoverPhase = FVector(FMath::FRandRange(0.f, 2.f * PI), FMath::FRandRange(0.f, 2.f * PI), FMath::FRandRange(0.f, 2.f * PI));
	LastLocation = Activation.SpawnLocation;

	Super::ActivateEnemy(Activation);
	MoveStartTime = GetWorld()->GetTimeSeconds();
	if (!bMoving)
	{
		GetWorldTimerManager().SetTimer(FirstAttackTimer, this, &ADroneEnemy::ScheduleNextAttack, FirstAttackDelay, false);
	}
	// 着いてからも漂い続けるので、動いている間はずっと更新する
	SetActorTickEnabled(true);
}

bool ADroneEnemy::IsWeakpointHit(const FShotHitInfo& Hit) const
{
	return Hit.HitComponent == Sensor;
}

bool ADroneEnemy::UpdateMovement(float DeltaSeconds)
{
	if (!IsActive() || DeltaSeconds <= 0.f)
	{
		return false;
	}
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - MoveStartTime);
	const FVector Hold = CurrentActivation.HoldLocation;
	const FVector Head = GetPlayerHeadLocation();
	const FRotator Facing(0.f, (Head - Hold).Rotation().Yaw, 0.f);

	// 停止位置のまわりの漂い(プレイヤーへ向いた向きで、前後・左右・上下に別々の速さで揺れる)
	auto HoverOffset = [&](float Time)
	{
		const FVector Local(
			HoverAmplitude.X * FMath::Sin(2.f * PI * HoverFrequency.X * Time + HoverPhase.X),
			HoverAmplitude.Y * FMath::Sin(2.f * PI * HoverFrequency.Y * Time + HoverPhase.Y),
			HoverAmplitude.Z * FMath::Sin(2.f * PI * HoverFrequency.Z * Time + HoverPhase.Z));
		return Facing.RotateVector(Local);
	};

	FVector Next;
	if (bMoving)
	{
		// 接近: なめらかに減速しながら弧を描く。終点で漂いの動きにつながるよう、漂いを少しずつ混ぜる
		const float A = FMath::Clamp(Elapsed / ApproachDuration, 0.f, 1.f);
		const float Ease = FMath::InterpEaseInOut(0.f, 1.f, A, 2.f);
		const float Bulge = FMath::Sin(PI * Ease);
		Next = FMath::Lerp(ApproachStart, Hold, Ease) + ApproachSide * ApproachSideCurve * Bulge + FVector(0.f, 0.f, ApproachRise * Bulge)
			+ HoverOffset(Elapsed) * Ease;
		if (A >= 1.f)
		{
			bMoving = false;
			GetWorldTimerManager().SetTimer(FirstAttackTimer, this, &ADroneEnemy::ScheduleNextAttack, FirstAttackDelay, false);
		}
	}
	else
	{
		Next = Hold + HoverOffset(Elapsed);
	}
	Next.Z = FMath::Max(Next.Z, MinHeight);

	// 向きはプレイヤーへ。動く向きへ機体を傾ける(左右の動きで横に、前後の動きで前に)
	const FVector Velocity = (Next - LastLocation) / DeltaSeconds;
	LastLocation = Next;
	const FRotator Look(0.f, (Head - Next).Rotation().Yaw, 0.f);
	const FVector LocalVel = Look.UnrotateVector(Velocity);
	const float Roll = FMath::Clamp(LocalVel.Y * 0.06f, -MaxBankDegrees, MaxBankDegrees);
	const float Pitch = FMath::Clamp(-LocalVel.X * 0.06f, -MaxBankDegrees, MaxBankDegrees);
	SetActorLocationAndRotation(Next, FRotator(Pitch, Look.Yaw, Roll));
	return true;
}

void ADroneEnemy::PerformAttack()
{
	// 連射: 1発目はすぐ、残りは少し間をあけて撃つ
	BurstRemaining = BurstCount;
	FireOneShot();
	if (BurstRemaining > 0)
	{
		GetWorldTimerManager().SetTimer(BurstTimer, this, &ADroneEnemy::FireOneShot, BurstInterval, true);
	}
}

void ADroneEnemy::FireOneShot()
{
	AEnemySpawner* Spawner = CurrentActivation.Spawner.Get();
	if (!Spawner || !IsActive() || BurstRemaining <= 0)
	{
		GetWorldTimerManager().ClearTimer(BurstTimer);
		return;
	}
	const bool bFirst = BurstRemaining == BurstCount;
	--BurstRemaining;
	const FVector Start = Sensor->GetComponentLocation();
	FVector Direction = (GetPlayerHeadLocation() - Start).GetSafeNormal();
	if (!bFirst && BurstSpreadDegrees > 0.f)
	{
		Direction = FMath::VRandCone(Direction, FMath::DegreesToRadians(BurstSpreadDegrees));
	}
	Spawner->FireProjectile(Start, Direction, GetStats().ProjectileSpeed, GetStats().ProjectileDamage);
	if (BurstRemaining <= 0)
	{
		GetWorldTimerManager().ClearTimer(BurstTimer);
	}
}
