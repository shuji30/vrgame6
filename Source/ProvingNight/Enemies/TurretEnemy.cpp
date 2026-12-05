#include "Enemies/TurretEnemy.h"
#include "Enemies/EnemyParts.h"
#include "Enemies/EnemySpawner.h"
#include "ProceduralMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ATurretEnemy::ATurretEnemy()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInterface* Mat = MatFinder.Object;

	// 高さ約1m: 円柱の台座(高さ50cm)の上に、向きを変える頭と砲身
	Base = EnemyParts::Make(this, TEXT("Base"), Root, CylinderFinder.Object, Mat, FVector(60.f, 60.f, 50.f), FVector(0.f, 0.f, 25.f), FRotator::ZeroRotator, true);
	HeadPivot = CreateDefaultSubobject<USceneComponent>(TEXT("HeadPivot"));
	HeadPivot->SetupAttachment(Root);
	HeadPivot->SetRelativeLocation(FVector(0.f, 0.f, 72.f));
	Head = EnemyParts::Make(this, TEXT("Head"), HeadPivot, CubeFinder.Object, Mat, FVector(50.f, 45.f, 35.f), FVector::ZeroVector, FRotator::ZeroRotator, true);
	// 円柱は高さ方向(Z)が長さ。Pitch -90 で前(+X)へ向ける
	Barrel = EnemyParts::Make(this, TEXT("Barrel"), HeadPivot, CylinderFinder.Object, Mat, FVector(10.f, 10.f, 60.f), FVector(52.f, 0.f, 4.f), FRotator(-90.f, 0.f, 0.f), true);
	BarrelRoot = EnemyParts::Make(this, TEXT("BarrelRoot"), HeadPivot, SphereFinder.Object, Mat, FVector(22.f, 22.f, 22.f), FVector(27.f, 0.f, 4.f), FRotator::ZeroRotator, true);

	AimLine = EnemyParts::Make(this, TEXT("AimLine"), Root, CylinderFinder.Object, Mat, FVector(100.f), FVector::ZeroVector, FRotator::ZeroRotator, false);
	AimLine->SetUsingAbsoluteLocation(true);
	AimLine->SetUsingAbsoluteRotation(true);
	AimLine->SetUsingAbsoluteScale(true);
	AimLine->SetVisibility(false);

	// 設計書 4章: 体力100、得点300
	DefaultStats.MaxHealth = 100.f;
	DefaultStats.BaseScore = 300;
	DefaultStats.LifeTime = 0.f;
	DefaultStats.AttackInterval = 3.f;
	DefaultStats.AttackIntervalRandom = 1.f;
	DefaultStats.AttackWarningTime = 2.f;
	DefaultStats.ProjectileSpeed = 800.f;
	DefaultStats.ProjectileDamage = 10.f;

	RingStartRadius = 150.f;
	RingEndRadius = 60.f;
	// ロックオンサイトは頭の高さに出す
	LockOnRing->SetRelativeLocation(FVector(0.f, 0.f, 72.f));
	ExplosionColor = FLinearColor(0.3f, 0.31f, 0.35f);
	ExplosionScale = 1.4f;
}

void ATurretEnemy::BeginPlay()
{
	Super::BeginPlay();
	BodyMaterials.Reset();
	BodyBaseColors.Reset();
	auto Add = [this](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		BodyMaterials.Add(Part->CreateAndSetMaterialInstanceDynamic(0));
		BodyBaseColors.Add(Color);
	};
	Add(Base, BodyColor);
	Add(Head, HeadColor);
	Add(Barrel, BodyColor);
	Add(BarrelRoot, WeakpointColor);
	RestoreColor();
	if (GlowMaterial)
	{
		AimLine->SetMaterial(0, GlowMaterial);
	}
	AimLineMid = AimLine->CreateAndSetMaterialInstanceDynamic(0);
	if (AimLineMid)
	{
		AimLineMid->SetVectorParameterValue(TEXT("Color"), AimLineColor);
	}
}

void ATurretEnemy::ActivateEnemy(const FEnemyActivation& Activation)
{
	bRisen = false;
	bAimLocked = false;
	AimLine->SetVisibility(false);
	Super::ActivateEnemy(Activation);
	// 床の下から据わる位置までせり上がる
	SetActorLocation(Activation.HoldLocation - FVector(0.f, 0.f, RiseDepth));
	RiseStartTime = GetWorld()->GetTimeSeconds();
	HeadPivot->SetWorldRotation(FRotator(0.f, (GetPlayerHeadLocation() - Activation.HoldLocation).Rotation().Yaw, 0.f));
	SetActorTickEnabled(true);
}

void ATurretEnemy::DeactivateEnemy()
{
	AimLine->SetVisibility(false);
	Super::DeactivateEnemy();
}

bool ATurretEnemy::IsWeakpointHit(const FShotHitInfo& Hit) const
{
	return Hit.HitComponent == BarrelRoot;
}

FVector ATurretEnemy::GetMuzzleLocation() const
{
	return HeadPivot->GetComponentLocation() + HeadPivot->GetForwardVector() * 84.f + HeadPivot->GetUpVector() * 4.f;
}

bool ATurretEnemy::UpdateMovement(float DeltaSeconds)
{
	if (!IsActive())
	{
		return false;
	}
	// タレットは数が少なく、頭の向きと予告線を毎フレーム合わせるので Tick で動かす
	if (!bRisen)
	{
		const float A = FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - RiseStartTime) / RiseTime, 0.f, 1.f);
		SetActorLocation(CurrentActivation.HoldLocation - FVector(0.f, 0.f, RiseDepth * (1.f - FMath::InterpEaseOut(0.f, 1.f, A, 2.f))));
		if (A >= 1.f)
		{
			bRisen = true;
			ScheduleNextAttack();
		}
	}

	// 予告: ロックオンサイトの残りが AimLineTime を切ったら、その時の頭の位置に狙いを固定して線を出す
	if (bAttackWarning && !bAimLocked && GetAttackWarningAlpha() * GetAttackWarningTime() <= AimLineTime)
	{
		bAimLocked = true;
		LockedTarget = GetPlayerHeadLocation();
	}
	if (!bAttackWarning && bAimLocked && !AimLine->IsVisible())
	{
		bAimLocked = false;
	}

	// 頭をプレイヤー(固定したらその点)へ向ける
	const FVector Target = bAimLocked ? LockedTarget : GetPlayerHeadLocation();
	const FRotator Wanted = (Target - HeadPivot->GetComponentLocation()).Rotation();
	HeadPivot->SetWorldRotation(FMath::RInterpConstantTo(HeadPivot->GetComponentRotation(), Wanted, DeltaSeconds, TurnSpeedDegrees));

	if (bAimLocked && bAttackWarning)
	{
		// 砲口から狙った点の先まで伸ばす
		const FVector Start = GetMuzzleLocation();
		const FVector Dir = (LockedTarget - Start).GetSafeNormal();
		const float Length = static_cast<float>(FVector::Dist(Start, LockedTarget)) * 1.5f;
		AimLine->SetWorldLocationAndRotation(Start + Dir * Length * 0.5f, FRotationMatrix::MakeFromZ(Dir).Rotator());
		AimLine->SetWorldScale3D(FVector(AimLineThickness / 100.f, AimLineThickness / 100.f, Length / 100.f));
		AimLine->SetVisibility(true);
	}
	else
	{
		AimLine->SetVisibility(false);
	}
	return true;
}

void ATurretEnemy::PerformAttack()
{
	AimLine->SetVisibility(false);
	AEnemySpawner* Spawner = CurrentActivation.Spawner.Get();
	if (!Spawner)
	{
		return;
	}
	// 予告線の上へ1発撃つ(固定する前に撃つことになったら、今の頭の位置へ)
	const FVector Target = bAimLocked ? LockedTarget : GetPlayerHeadLocation();
	const FVector Start = GetMuzzleLocation();
	Spawner->FireProjectile(Start, (Target - Start).GetSafeNormal(), GetStats().ProjectileSpeed, GetStats().ProjectileDamage);
	bAimLocked = false;
}
