#include "Enemies/BossDrone.h"
#include "Enemies/EnemyParts.h"
#include "Enemies/EnemySpawner.h"
#include "Core/VRShooterPawn.h"
#include "ProvingNight.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// 装甲板の位置: 閉じているときと開いたとき(ボスの中心から、cm)
	const FVector ArmorClosed(140.f, 40.f, 0.f);
	const FVector ArmorOpened(118.f, 135.f, 0.f);
	const float ArmorOpenYaw = 55.f;
	// 体力バーの幅(cm)
	const float HealthBarWidth = 296.f;
}

ABossDrone::ABossDrone()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UStaticMesh* Cube = CubeFinder.Object;
	UStaticMesh* Sphere = SphereFinder.Object;
	UStaticMesh* Cylinder = CylinderFinder.Object;
	UMaterialInterface* Mat = MatFinder.Object;
	using EnemyParts::Make;

	// 胴体: 幅3m の平たい円盤と、上のふくらみ、左右へ伸びる腕(+X がプレイヤーの方)
	Body = Make(this, TEXT("Body"), Root, Sphere, Mat, FVector(200.f, 300.f, 80.f), FVector::ZeroVector, FRotator::ZeroRotator, true);
	Dome = Make(this, TEXT("Dome"), Root, Sphere, Mat, FVector(110.f, 130.f, 70.f), FVector(-10.f, 0.f, 35.f), FRotator::ZeroRotator, true);
	Arms = Make(this, TEXT("Arms"), Root, Cube, Mat, FVector(40.f, 380.f, 16.f), FVector(-10.f, 0.f, 0.f), FRotator::ZeroRotator, true);

	// 腕の先のローター基部(段階2の弱点)とプロペラ
	LeftRotorBase = Make(this, TEXT("LeftRotorBase"), Root, Cylinder, Mat, FVector(70.f, 70.f, 45.f), FVector(-10.f, -190.f, 5.f), FRotator::ZeroRotator, true);
	RightRotorBase = Make(this, TEXT("RightRotorBase"), Root, Cylinder, Mat, FVector(70.f, 70.f, 45.f), FVector(-10.f, 190.f, 5.f), FRotator::ZeroRotator, true);
	for (int32 Side = 0; Side < 2; ++Side)
	{
		for (int32 Blade = 0; Blade < 2; ++Blade)
		{
			RotorBlades.Add(Make(this, *FString::Printf(TEXT("RotorBlade%d_%d"), Side, Blade), Root, Cube, Mat,
				FVector(180.f, 12.f, 3.f), FVector(-10.f, Side == 0 ? -190.f : 190.f, 32.f), FRotator(0.f, Blade * 90.f, 0.f), false));
		}
	}

	// 下のセンサー(段階1の弱点)、正面の装甲板と中のコア(段階3の弱点)、下の銃身
	Sensor = Make(this, TEXT("Sensor"), Root, Sphere, Mat, FVector(55.f, 55.f, 55.f), FVector(20.f, 0.f, -45.f), FRotator::ZeroRotator, true);
	Core = Make(this, TEXT("Core"), Root, Sphere, Mat, FVector(60.f, 60.f, 60.f), FVector(105.f, 0.f, 0.f), FRotator::ZeroRotator, true);
	LeftArmor = Make(this, TEXT("LeftArmor"), Root, Cube, Mat, FVector(14.f, 80.f, 80.f), FVector(ArmorClosed.X, -ArmorClosed.Y, ArmorClosed.Z), FRotator::ZeroRotator, true);
	RightArmor = Make(this, TEXT("RightArmor"), Root, Cube, Mat, FVector(14.f, 80.f, 80.f), ArmorClosed, FRotator::ZeroRotator, true);
	// 円柱は高さ方向(Z)が長さ。Pitch -90 で前(+X)へ向ける
	LeftGun = Make(this, TEXT("LeftGun"), Root, Cylinder, Mat, FVector(14.f, 14.f, 70.f), FVector(60.f, -80.f, -35.f), FRotator(-90.f, 0.f, 0.f), true);
	RightGun = Make(this, TEXT("RightGun"), Root, Cylinder, Mat, FVector(14.f, 14.f, 70.f), FVector(60.f, 80.f, -35.f), FRotator(-90.f, 0.f, 0.f), true);

	// 頭上の体力バー(プレイヤーの方を向く板)
	HealthBarBack = Make(this, TEXT("HealthBarBack"), Root, Cube, Mat, FVector(2.f, 300.f, 14.f), FVector(0.f, 0.f, 150.f), FRotator::ZeroRotator, false);
	HealthBarFill = Make(this, TEXT("HealthBarFill"), Root, Cube, Mat, FVector(3.f, HealthBarWidth, 10.f), FVector(1.5f, 0.f, 150.f), FRotator::ZeroRotator, false);

	// 光線と予告線。ワールド座標で置き直すので、ボスの動きには付いていかない
	Laser = Make(this, TEXT("Laser"), Root, Cylinder, Mat, FVector(100.f), FVector::ZeroVector, FRotator::ZeroRotator, false);
	Laser->SetUsingAbsoluteLocation(true);
	Laser->SetUsingAbsoluteRotation(true);
	Laser->SetUsingAbsoluteScale(true);
	Laser->SetVisibility(false);
	LaserPreview = Make(this, TEXT("LaserPreview"), Root, Cube, Mat, FVector(100.f), FVector::ZeroVector, FRotator::ZeroRotator, false);
	LaserPreview->SetUsingAbsoluteLocation(true);
	LaserPreview->SetUsingAbsoluteRotation(true);
	LaserPreview->SetUsingAbsoluteScale(true);
	LaserPreview->SetVisibility(false);

	// 設計書 4章・15章: 体力1000、得点5000
	DefaultStats.MaxHealth = 1000.f;
	DefaultStats.BaseScore = 5000;
	DefaultStats.WeakpointDamageMultiplier = 1.f;
	DefaultStats.BullseyeScoreMultiplier = 1.f;
	DefaultStats.MoveSpeed = 0.f;
	DefaultStats.LifeTime = 0.f;
	DefaultStats.AttackInterval = 2.5f;
	DefaultStats.AttackIntervalRandom = 0.5f;
	DefaultStats.AttackWarningTime = 2.f;
	DefaultStats.ProjectileSpeed = 750.f;
	DefaultStats.ProjectileDamage = 10.f;

	RingStartRadius = 380.f;
	RingEndRadius = 170.f;
	ExplosionScale = 3.f;
	ExplosionColor = FLinearColor(0.9f, 0.4f, 0.1f);
}

void ABossDrone::BeginPlay()
{
	Super::BeginPlay();
	SetupColors();
}

void ABossDrone::SetupColors()
{
	BodyMaterials.Reset();
	BodyBaseColors.Reset();
	PartMaterialIndex.Reset();
	auto Add = [this](UStaticMeshComponent* Part, const FLinearColor& Color, bool bGlow)
	{
		if (bGlow && GlowMaterial)
		{
			Part->SetMaterial(0, GlowMaterial);
		}
		PartMaterialIndex.Add(Part, BodyMaterials.Num());
		BodyMaterials.Add(Part->CreateAndSetMaterialInstanceDynamic(0));
		BodyBaseColors.Add(Color);
	};
	Add(Body, BodyColor, false);
	Add(Dome, BodyColor, false);
	Add(Arms, BodyColor, false);
	Add(LeftRotorBase, DimColor, false);
	Add(RightRotorBase, DimColor, false);
	for (UStaticMeshComponent* Blade : RotorBlades)
	{
		Add(Blade, ArmorColor, false);
	}
	Add(Sensor, WeakpointColor, false);
	Add(Core, CoreGlowColor, true);
	Add(LeftArmor, ArmorColor, false);
	Add(RightArmor, ArmorColor, false);
	Add(LeftGun, ArmorColor, false);
	Add(RightGun, ArmorColor, false);
	CoreMid = BodyMaterials[PartMaterialIndex[Core]];

	// 当たっても色を変えない部品
	if (UMaterialInstanceDynamic* BackMid = HealthBarBack->CreateAndSetMaterialInstanceDynamic(0))
	{
		BackMid->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.02f, 0.02f, 0.03f));
	}
	if (GlowMaterial)
	{
		HealthBarFill->SetMaterial(0, GlowMaterial);
		Laser->SetMaterial(0, GlowMaterial);
		LaserPreview->SetMaterial(0, GlowMaterial);
	}
	HealthBarMid = HealthBarFill->CreateAndSetMaterialInstanceDynamic(0);
	if (HealthBarMid)
	{
		HealthBarMid->SetVectorParameterValue(TEXT("Color"), HealthBarColor);
	}
	LaserMid = Laser->CreateAndSetMaterialInstanceDynamic(0);
	if (LaserMid)
	{
		LaserMid->SetVectorParameterValue(TEXT("Color"), LaserColor);
	}
	PreviewMid = LaserPreview->CreateAndSetMaterialInstanceDynamic(0);
	if (PreviewMid)
	{
		PreviewMid->SetVectorParameterValue(TEXT("Color"), LaserColor * 0.6f);
	}
	RestoreColor();
}

void ABossDrone::SetPartColor(UStaticMeshComponent* Part, const FLinearColor& Color)
{
	if (const int32* Index = PartMaterialIndex.Find(Part))
	{
		BodyBaseColors[*Index] = Color;
		if (BodyMaterials[*Index])
		{
			BodyMaterials[*Index]->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
}

void ABossDrone::UpdateWeakpointColors()
{
	// 今の段階の弱点だけを目立つ色にする。段階2のローター基部は、攻撃の予告中に強く光る
	SetPartColor(Sensor, BossPhase == 1 ? WeakpointColor : DimColor);
	const FLinearColor RotorColor = BossPhase == 2 ? (bAttackWarning ? RotorGlowColor : WeakpointColor * 0.6f) : DimColor;
	SetPartColor(LeftRotorBase, RotorColor);
	SetPartColor(RightRotorBase, RotorColor);
}

void ABossDrone::UpdateHealthBar()
{
	const float Ratio = FMath::Clamp(Health / FMath::Max(1.f, GetStats().MaxHealth), 0.f, 1.f);
	HealthBarFill->SetVisibility(Ratio > 0.f);
	HealthBarFill->SetRelativeScale3D(FVector(0.03f, FMath::Max(0.001f, HealthBarWidth * Ratio / 100.f), 0.1f));
	// 左端をそろえて、右から減る(プレイヤーから見て)
	HealthBarFill->SetRelativeLocation(FVector(1.5f, HealthBarWidth * (1.f - Ratio) * 0.5f, 150.f));
}

void ABossDrone::ActivateEnemy(const FEnemyActivation& Activation)
{
	GetWorldTimerManager().ClearTimer(FirstAttackTimer);
	GetWorldTimerManager().ClearTimer(BurstTimer);
	GetWorldTimerManager().ClearTimer(TransitionTimer);
	BossPhase = 1;
	bArrived = false;
	bTransitioning = false;
	bLaserPending = false;
	bNextAttackIsLaser = true;
	bLastWarning = false;
	ArmorOpen = 0.f;
	StrafeTime = 0.f;
	LastStrafe = 0.f;
	BurstRemaining = 0;
	StopLaser();
	LaserPreview->SetVisibility(false);
	LeftArmor->SetRelativeLocationAndRotation(FVector(ArmorClosed.X, -ArmorClosed.Y, ArmorClosed.Z), FRotator::ZeroRotator);
	RightArmor->SetRelativeLocationAndRotation(ArmorClosed, FRotator::ZeroRotator);

	Super::ActivateEnemy(Activation);
	ApproachStart = Activation.SpawnLocation + FVector(0.f, 0.f, ApproachRise);
	SetActorLocation(ApproachStart);
	MoveStartTime = GetWorld()->GetTimeSeconds();
	UpdateWeakpointColors();
	RestoreColor();
	UpdateHealthBar();
	SetActorTickEnabled(true);
	UE_LOG(LogProvingNight, Log, TEXT("Boss: appear"));
}

void ABossDrone::DeactivateEnemy()
{
	GetWorldTimerManager().ClearTimer(FirstAttackTimer);
	GetWorldTimerManager().ClearTimer(BurstTimer);
	GetWorldTimerManager().ClearTimer(TransitionTimer);
	StopLaser();
	LaserPreview->SetVisibility(false);
	Super::DeactivateEnemy();
}

float ABossDrone::GetAttackWarningTime() const
{
	return BossPhase == 1 ? Phase1WarningTime : LaterWarningTime;
}

bool ABossDrone::IsWeakpointHit(const FShotHitInfo& Hit) const
{
	switch (BossPhase)
	{
	case 1:
		return Hit.HitComponent == Sensor;
	case 2:
		return Hit.HitComponent == LeftRotorBase || Hit.HitComponent == RightRotorBase;
	default:
		return Hit.HitComponent == Core && ArmorOpen > 0.9f;
	}
}

FVector ABossDrone::GetWeakpointLocation() const
{
	switch (BossPhase)
	{
	case 1:
		return Sensor->GetComponentLocation();
	case 2:
		return LeftRotorBase->GetComponentLocation();
	default:
		return Core->GetComponentLocation();
	}
}

bool ABossDrone::ReceiveShot_Implementation(const FShotHitInfo& Hit)
{
	if (!bActive)
	{
		return false;
	}
	if (bTransitioning)
	{
		// 段階の切り替わり中は効かない(弾は止める)
		if (HitSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, HitSound, Hit.HitLocation, HitSoundVolume * 0.5f, HitSoundPitch * 0.7f);
		}
		return true;
	}

	const FEnemyStats& Stats = GetStats();
	const bool bWeak = IsWeakpointHit(Hit);
	const float Damage = Hit.Damage * (bWeak ? Stats.WeakpointDamageMultiplier : NonWeakpointDamageMultiplier);
	// 段階の境目を一度に越えないよう、境目で止める
	const float Floor = BossPhase == 1 ? Phase2Health : (BossPhase == 2 ? Phase3Health : 0.f);
	Health = FMath::Max(Health - Damage, Floor);
	UpdateHealthBar();

	if (Health <= 0.f)
	{
		Defeat(Hit);
		return true;
	}

	if (USoundBase* Sound = (bWeak && WeakpointHitSound) ? WeakpointHitSound.Get() : HitSound.Get())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Hit.HitLocation, HitSoundVolume, bWeak ? WeakpointHitSoundPitch : HitSoundPitch);
	}
	FlashHit(bWeak);

	if (Health <= Floor)
	{
		BeginPhaseTransition(BossPhase + 1);
	}
	return true;
}

void ABossDrone::BeginPhaseTransition(int32 NextPhase)
{
	bTransitioning = true;
	TransitionTarget = NextPhase;
	TransitionStart = GetWorld()->GetTimeSeconds();
	// 攻撃をやめる
	GetWorldTimerManager().ClearTimer(AttackTimer);
	GetWorldTimerManager().ClearTimer(FirstAttackTimer);
	GetWorldTimerManager().ClearTimer(BurstTimer);
	BurstRemaining = 0;
	bLaserPending = false;
	StopLaser();
	LaserPreview->SetVisibility(false);
	CancelAttackWarning();
	// 切り替わりの合図: 胴体の小さな爆発と警告音(管制AIの音声はベータで足す)
	if (AEnemySpawner* Spawner = CurrentActivation.Spawner.Get())
	{
		Spawner->PlayExplosion(GetActorLocation() + GetActorUpVector() * 40.f, ExplosionColor, 1.2f);
	}
	if (WarningSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, WarningSound, GetActorLocation(), WarningSoundVolume * 1.5f, WarningSoundPitch * 0.6f);
	}
	GetWorldTimerManager().SetTimer(TransitionTimer, this, &ABossDrone::FinishPhaseTransition, PhaseTransitionTime, false);
	UE_LOG(LogProvingNight, Log, TEXT("Boss: phase %d -> %d (health %.0f)"), BossPhase, NextPhase, Health);
}

void ABossDrone::FinishPhaseTransition()
{
	if (!bActive)
	{
		return;
	}
	BossPhase = TransitionTarget;
	bTransitioning = false;
	ArmorOpen = BossPhase >= 3 ? 1.f : 0.f;
	UpdateWeakpointColors();
	SpawnEscorts();
	ScheduleNextAttack();
}

void ABossDrone::SpawnEscorts()
{
	AEnemySpawner* Spawner = CurrentActivation.Spawner.Get();
	if (!Spawner || !EscortClass)
	{
		return;
	}
	for (int32 i = 0; i < EscortsPerPhase; ++i)
	{
		// 左右に1機ずつ。3機目以降は外側へ
		const float Side = (i % 2 == 0) ? -1.f : 1.f;
		const float Angle = Side * (30.f + 12.f * (i / 2));
		Spawner->SpawnExtraEnemy(EscortClass, Angle, 2000.f, 800.f + 100.f * i, 250.f);
	}
}

bool ABossDrone::UpdateMovement(float DeltaSeconds)
{
	if (!bActive)
	{
		return false;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	const FVector Hold = CurrentActivation.HoldLocation;
	const FVector Head = GetPlayerHeadLocation();
	const FRotator Facing(0.f, (Head - Hold).Rotation().Yaw, 0.f);

	FVector Location;
	float Strafe = 0.f;
	if (!bArrived)
	{
		// 奥の高いところから降りてきて止まる
		const float A = FMath::Clamp(static_cast<float>(Now - MoveStartTime) / ApproachTime, 0.f, 1.f);
		Location = FMath::Lerp(ApproachStart, Hold, FMath::InterpEaseOut(0.f, 1.f, A, 2.f));
		if (A >= 1.f)
		{
			bArrived = true;
			HoverStartTime = Now;
			GetWorldTimerManager().SetTimer(FirstAttackTimer, this, &ABossDrone::ScheduleNextAttack, FirstAttackDelay, false);
		}
	}
	else
	{
		// 上下に漂い、段階2以降は左右にも動く
		const float T = static_cast<float>(Now - HoverStartTime);
		const float Bob = BobAmplitude * FMath::Sin(2.f * PI * T / BobPeriod);
		if (BossPhase >= 2 || (bTransitioning && TransitionTarget >= 2))
		{
			StrafeTime += DeltaSeconds;
		}
		Strafe = StrafeAmplitude * FMath::Sin(2.f * PI * StrafeTime / StrafePeriod);
		Location = Hold + Facing.RotateVector(FVector(0.f, Strafe, 0.f)) + FVector(0.f, 0.f, Bob);
	}

	// プレイヤーの方を向き、左右に動く向きへ少し傾く
	const float StrafeSpeed = DeltaSeconds > 0.f ? (Strafe - LastStrafe) / DeltaSeconds : 0.f;
	LastStrafe = Strafe;
	const float Bank = FMath::Clamp(StrafeSpeed * 0.03f, -MaxBankDegrees, MaxBankDegrees);
	SetActorLocationAndRotation(Location, FRotator(0.f, (Head - Location).Rotation().Yaw, Bank));

	// プロペラを回す
	RotorAngle = FMath::Fmod(RotorAngle + RotorSpinDegrees * DeltaSeconds, 360.f);
	for (int32 i = 0; i < RotorBlades.Num(); ++i)
	{
		RotorBlades[i]->SetRelativeRotation(FRotator(0.f, RotorAngle + (i % 2) * 90.f, 0.f));
	}

	// 段階3への切り替わりで装甲板を開く
	if (bTransitioning && TransitionTarget >= 3)
	{
		ArmorOpen = FMath::Clamp(static_cast<float>(Now - TransitionStart) / PhaseTransitionTime, 0.f, 1.f);
	}
	const FVector ArmorPos = FMath::Lerp(ArmorClosed, ArmorOpened, ArmorOpen);
	LeftArmor->SetRelativeLocationAndRotation(FVector(ArmorPos.X, -ArmorPos.Y, ArmorPos.Z), FRotator(0.f, -ArmorOpenYaw * ArmorOpen, 0.f));
	RightArmor->SetRelativeLocationAndRotation(ArmorPos, FRotator(0.f, ArmorOpenYaw * ArmorOpen, 0.f));

	// 攻撃の予告が始まった瞬間: 段階2はローター基部を光らせ、段階3は光線か連射かを決める
	if (bAttackWarning != bLastWarning)
	{
		bLastWarning = bAttackWarning;
		if (bAttackWarning && BossPhase >= 3)
		{
			bLaserPending = bNextAttackIsLaser;
			bNextAttackIsLaser = !bNextAttackIsLaser;
		}
		UpdateWeakpointColors();
	}
	UpdateLaserPreview();
	if (bSweeping)
	{
		UpdateLaser();
	}
	return true;
}

void ABossDrone::PerformAttack()
{
	if (bTransitioning || !bActive)
	{
		return;
	}
	if (bLaserPending)
	{
		bLaserPending = false;
		StartLaser();
		return;
	}
	BurstRemaining = BossPhase == 1 ? Phase1BurstCount : LaterBurstCount;
	FireOneShot();
	if (BurstRemaining > 0)
	{
		GetWorldTimerManager().SetTimer(BurstTimer, this, &ABossDrone::FireOneShot, BurstInterval, true);
	}
}

void ABossDrone::FireOneShot()
{
	AEnemySpawner* Spawner = CurrentActivation.Spawner.Get();
	if (!Spawner || !bActive || BurstRemaining <= 0 || bTransitioning)
	{
		GetWorldTimerManager().ClearTimer(BurstTimer);
		return;
	}
	const int32 Total = BossPhase == 1 ? Phase1BurstCount : LaterBurstCount;
	const bool bFirst = BurstRemaining == Total;
	// 左右の銃身から交互に撃つ
	UStaticMeshComponent* Gun = (BurstRemaining % 2 == 0) ? LeftGun : RightGun;
	--BurstRemaining;
	const FVector Start = Gun->GetComponentLocation() + GetActorForwardVector() * 40.f;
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

FTransform ABossDrone::GetPlayerFrame() const
{
	// スポナーはプレイヤーの立ち位置の床にあり、正面(X)が敵の方を向いている
	if (const AEnemySpawner* Spawner = CurrentActivation.Spawner.Get())
	{
		return Spawner->GetActorTransform();
	}
	const FVector Head = GetPlayerHeadLocation();
	return FTransform(FRotator(0.f, (GetActorLocation() - Head).Rotation().Yaw, 0.f), Head - FVector(0.f, 0.f, 160.f));
}

void ABossDrone::StartLaser()
{
	bSweeping = true;
	bLaserHitThisSweep = false;
	SweepStart = GetWorld()->GetTimeSeconds();
	SweepDirection = FMath::RandBool() ? 1.f : -1.f;
	LastSweepLateral = -SweepDirection * LaserSweepHalfWidth;
	LaserPreview->SetVisibility(false);
	Laser->SetVisibility(true);
	if (WarningSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, WarningSound, Core->GetComponentLocation(), WarningSoundVolume * 1.5f, WarningSoundPitch * 0.4f);
	}
	UpdateLaser();
}

void ABossDrone::UpdateLaser()
{
	const float A = static_cast<float>(GetWorld()->GetTimeSeconds() - SweepStart) / LaserSweepTime;
	if (A >= 1.f)
	{
		StopLaser();
		return;
	}
	// プレイヤーの位置で床から LaserHeight の高さを、左右に払う
	const float Lateral = FMath::Lerp(-SweepDirection * LaserSweepHalfWidth, SweepDirection * LaserSweepHalfWidth, A);
	const FTransform Frame = GetPlayerFrame();
	const FVector Target = Frame.TransformPosition(FVector(0.f, Lateral, LaserHeight));
	const FVector Start = Core->GetComponentLocation();
	const FVector Dir = Target - Start;
	const FVector End = Start + Dir * 1.8f;   // プレイヤーの後ろまで伸ばす
	const float Length = static_cast<float>((End - Start).Size());
	Laser->SetWorldLocationAndRotation((Start + End) * 0.5f, FRotationMatrix::MakeFromZ(Dir.GetSafeNormal()).Rotator());
	Laser->SetWorldScale3D(FVector(LaserThickness / 100.f, LaserThickness / 100.f, Length / 100.f));

	// 当たり: 光線が頭の左右の位置を通り過ぎたとき、頭が光線の高さより上にあれば当たる(しゃがめば避けられる)
	if (!bLaserHitThisSweep)
	{
		if (AVRShooterPawn* Player = Cast<AVRShooterPawn>(CurrentActivation.Player.Get()))
		{
			const FVector HeadLocal = Frame.InverseTransformPosition(GetPlayerHeadLocation());
			const float Lo = FMath::Min(LastSweepLateral, Lateral) - LaserThickness;
			const float Hi = FMath::Max(LastSweepLateral, Lateral) + LaserThickness;
			if (HeadLocal.Y >= Lo && HeadLocal.Y <= Hi && HeadLocal.Z > LaserHeight - LaserHitMargin)
			{
				bLaserHitThisSweep = true;
				Player->ApplyPlayerDamage(LaserDamage);
				UE_LOG(LogProvingNight, Log, TEXT("Boss: laser hit (head %.0f cm)"), HeadLocal.Z);
			}
		}
	}
	LastSweepLateral = Lateral;
}

void ABossDrone::StopLaser()
{
	bSweeping = false;
	Laser->SetVisibility(false);
}

void ABossDrone::UpdateLaserPreview()
{
	const bool bShow = bActive && bAttackWarning && bLaserPending && !bSweeping;
	LaserPreview->SetVisibility(bShow);
	if (!bShow)
	{
		return;
	}
	// プレイヤーの少し前に、光線が通る高さを横線で示す(光線はコアから斜めに来るので、その位置での高さにする)
	const FTransform Frame = GetPlayerFrame();
	const FVector CoreLocal = Frame.InverseTransformPosition(Core->GetComponentLocation());
	const float T = CoreLocal.X > 1.f ? FMath::Clamp(LaserPreviewDistance / CoreLocal.X, 0.f, 1.f) : 0.f;
	const float Height = LaserHeight + (CoreLocal.Z - LaserHeight) * T;
	LaserPreview->SetWorldLocationAndRotation(Frame.TransformPosition(FVector(LaserPreviewDistance, 0.f, Height)), Frame.GetRotation());
	LaserPreview->SetWorldScale3D(FVector(0.01f, LaserSweepHalfWidth * 2.f / 100.f, 0.015f));
}

void ABossDrone::Defeat(const FShotHitInfo& Hit)
{
	// 大小の爆発を重ねる
	AEnemySpawner* Spawner = CurrentActivation.Spawner.Get();
	if (Spawner)
	{
		Spawner->PlayExplosion(GetActorLocation(), ExplosionColor, ExplosionScale);
		for (int32 i = 1; i < DefeatExplosionCount; ++i)
		{
			const FVector Offset = FMath::VRand() * FMath::FRandRange(0.4f, 1.f) * DefeatExplosionSpread;
			Spawner->PlayExplosion(GetActorLocation() + Offset, ExplosionColor, ExplosionScale * FMath::FRandRange(0.4f, 0.7f));
		}
	}
	if (USoundBase* Sound = DefeatSound ? DefeatSound.Get() : HitSound.Get())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), DefeatSoundVolume * 1.5f, DefeatSoundPitch * 0.6f);
	}
	UE_LOG(LogProvingNight, Log, TEXT("Boss: defeated"));
	OnDefeated.Broadcast(this, GetStats().BaseScore, false);
	// 残りの護衛も一緒に爆発させる(得点なし)。場が空けばシーンクリア
	if (Spawner)
	{
		Spawner->DestroyOtherEnemies(this);
	}
	DeactivateEnemy();
}
