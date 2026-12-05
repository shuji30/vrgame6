#include "Enemies/CarEnemy.h"
#include "Enemies/EnemyParts.h"
#include "Enemies/EnemySpawner.h"
#include "Stage/ScrollingScenery.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ACarEnemy::ACarEnemy()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// 長さ 4.4m、幅 2m の車体(Blender のモデルがなければ箱)。原点は路面
	Body = EnemyParts::Make(this, TEXT("Body"), Root, CubeFinder.Object, MatFinder.Object, FVector(440.f, 200.f, 110.f), FVector(0.f, 0.f, 85.f), FRotator::ZeroRotator, true);
	const FVector WheelPos[] = { FVector(-140.f, -95.f, 35.f), FVector(-140.f, 95.f, 35.f), FVector(140.f, -95.f, 35.f), FVector(140.f, 95.f, 35.f) };
	for (int32 i = 0; i < 4; ++i)
	{
		Wheels.Add(EnemyParts::Make(this, *FString::Printf(TEXT("Wheel%d"), i), Root, CylinderFinder.Object, MatFinder.Object,
			FVector(70.f, 70.f, 30.f), WheelPos[i], FRotator(0.f, 0.f, 90.f), true));
	}
	// 屋根の銃座: 銃身は前(-X)へ向け、頭(弱点)は銃身の根元
	TurretHead = EnemyParts::Make(this, TEXT("TurretHead"), Root, SphereFinder.Object, MatFinder.Object, FVector(45.f, 45.f, 40.f), FVector(15.f, 0.f, 195.f), FRotator::ZeroRotator, true);
	TurretBarrel = EnemyParts::Make(this, TEXT("TurretBarrel"), Root, CylinderFinder.Object, MatFinder.Object, FVector(10.f, 10.f, 70.f), FVector(-35.f, 0.f, 195.f), FRotator(90.f, 0.f, 0.f), true);

	// 設計書 23章: 体力100、基礎点400
	DefaultStats.MaxHealth = 100.f;
	DefaultStats.BaseScore = 400;
	DefaultStats.MoveSpeed = 2500.f;
	DefaultStats.LifeTime = 0.f;
	DefaultStats.AttackInterval = 2.5f;
	DefaultStats.AttackIntervalRandom = 1.f;
	DefaultStats.AttackWarningTime = 1.5f;
	DefaultStats.ProjectileSpeed = 800.f;
	DefaultStats.ProjectileDamage = 10.f;

	RingStartRadius = 220.f;
	RingEndRadius = 90.f;
	ExplosionScale = 2.f;
	ExplosionColor = FLinearColor(0.2f, 0.21f, 0.24f);
}

void ACarEnemy::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (BodyMeshAsset)
	{
		Body->SetStaticMesh(BodyMeshAsset);
		Body->EmptyOverrideMaterials();
		Body->SetRelativeLocation(FVector::ZeroVector);
		Body->SetRelativeScale3D(FVector::OneVector);
	}
}

void ACarEnemy::BeginPlay()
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
	for (UStaticMeshComponent* Wheel : Wheels)
	{
		Add(Wheel, FLinearColor(0.02f, 0.02f, 0.02f));
	}
	Add(TurretBarrel, TurretColor);
	Add(TurretHead, TurretHeadColor);
	RestoreColor();
}

void ACarEnemy::ActivateEnemy(const FEnemyActivation& Activation)
{
	GetWorldTimerManager().ClearTimer(FirstAttackTimer);
	GetWorldTimerManager().ClearTimer(BurstTimer);
	BurstRemaining = 0;
	bCrashing = false;
	bMoving = !Activation.SpawnLocation.Equals(Activation.HoldLocation, 5.f);
	ApproachStart = Activation.SpawnLocation;
	ApproachDuration = FMath::Max(0.1f, static_cast<float>(FVector::Dist(Activation.SpawnLocation, Activation.HoldLocation)) / FMath::Max(1.f, GetStats().MoveSpeed));
	WeavePhase = FVector2D(FMath::FRandRange(0.f, 2.f * PI), FMath::FRandRange(0.f, 2.f * PI));
	LastLocation = Activation.SpawnLocation;
	LastLateral = Activation.SpawnLocation.Y;
	// 追跡戦の流れる道路があれば、それに沿って走る(設計書 23章)
	if (!Scenery.IsValid())
	{
		for (TActorIterator<AScrollingScenery> It(GetWorld()); It; ++It)
		{
			Scenery = *It;
			break;
		}
	}

	Super::ActivateEnemy(Activation);
	MoveStartTime = GetWorld()->GetTimeSeconds();
	if (!bMoving)
	{
		GetWorldTimerManager().SetTimer(FirstAttackTimer, this, &ACarEnemy::ScheduleNextAttack, FirstAttackDelay, false);
	}
	SetActorTickEnabled(true);
}

bool ACarEnemy::IsWeakpointHit(const FShotHitInfo& Hit) const
{
	return Hit.HitComponent == TurretHead;
}

bool ACarEnemy::UpdateMovement(float DeltaSeconds)
{
	if (!IsActive() || DeltaSeconds <= 0.f)
	{
		return false;
	}
	if (bCrashing)
	{
		UpdateCrash();
		return true;
	}
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - MoveStartTime);
	const FVector Hold = CurrentActivation.HoldLocation;
	const FVector Head = GetPlayerHeadLocation();
	const FRotator Facing(0.f, (Head - Hold).Rotation().Yaw, 0.f);

	// 止まる位置のまわりで前後と左右に揺れる(左右に車線を変えるような動き)
	auto Weave = [&](float Time)
	{
		return Facing.RotateVector(FVector(
			WeaveAmplitude.X * FMath::Sin(2.f * PI * WeaveFrequency.X * Time + WeavePhase.X),
			WeaveAmplitude.Y * FMath::Sin(2.f * PI * WeaveFrequency.Y * Time + WeavePhase.Y),
			0.f));
	};

	FVector Next;
	float WeaveFade = 1.f;
	FVector Base = Hold;
	if (bMoving)
	{
		// 追い上げ: 減速しながら近づき、揺れの動きへつなげる
		const float A = FMath::Clamp(Elapsed / ApproachDuration, 0.f, 1.f);
		const float Ease = FMath::InterpEaseOut(0.f, 1.f, A, 2.f);
		Base = FMath::Lerp(ApproachStart, Hold, Ease);
		// 追い上げの途中から蛇行を始める(半分を過ぎたら振れ幅いっぱい)
		WeaveFade = FMath::Min(1.f, A * 2.f);
		if (A >= 1.f)
		{
			bMoving = false;
			GetWorldTimerManager().SetTimer(FirstAttackTimer, this, &ACarEnemy::ScheduleNextAttack, FirstAttackDelay, false);
		}
	}

	if (const AScrollingScenery* Road = Scenery.Get())
	{
		// 道路に沿って走る: 荷台からの距離(X)と横のずれ(Y)を、曲がった道路の上の点に直す
		// 追尾: ワゴン車がブレーキをかけると詰め(加速度が負)、加速すると離される
		const float Pursuit = FMath::Clamp(Road->GetVanAcceleration() * PursuitLag, -MaxPursuitOffset, MaxPursuitOffset);
		const float Distance = FMath::Max(MinDistance,
			Base.X + WeaveAmplitude.X * FMath::Sin(2.f * PI * WeaveFrequency.X * Elapsed + WeavePhase.X) * WeaveFade + Pursuit);
		const float Lateral = Base.Y + WeaveAmplitude.Y * FMath::Sin(2.f * PI * WeaveFrequency.Y * Elapsed + WeavePhase.Y) * WeaveFade;
		float RoadYaw = 0.f;
		Road->GetRoadPoint(Distance, Lateral, Next, RoadYaw);
		LastDistance = Distance;
		Next.Z = Hold.Z;
		// 向き: 道路に沿い(前の -X がプレイヤーの方)、横へ動くときはその向きへ少しハンドルを切り、外側へ少し傾く
		const float LateralSpeed = (Lateral - LastLateral) / DeltaSeconds;
		LastLateral = Lateral;
		LastLocation = Next;
		const float Steer = FMath::Clamp(-LateralSpeed * 0.05f, -MaxSteerDegrees, MaxSteerDegrees);
		const float Roll = FMath::Clamp(LateralSpeed * 0.015f, -MaxRollDegrees, MaxRollDegrees);
		SetActorLocationAndRotation(Next, FRotator(0.f, RoadYaw + Steer, Roll));
		SpinWheels(DeltaSeconds);
		return true;
	}

	Next = Base + Weave(Elapsed) * WeaveFade;
	Next.Z = Hold.Z;

	// 向き: 前(-X)をプレイヤーへ。左右に動くときはその向きへ少し回り、外側へ少し傾く
	const FVector Velocity = (Next - LastLocation) / DeltaSeconds;
	LastLocation = Next;
	const FRotator Look(0.f, (Next - Head).Rotation().Yaw, 0.f);   // +X がプレイヤーと反対(車の後ろ)
	const FVector LocalVel = Look.UnrotateVector(Velocity);
	const float Steer = FMath::Clamp(-LocalVel.Y * 0.05f, -MaxSteerDegrees, MaxSteerDegrees);
	const float Roll = FMath::Clamp(LocalVel.Y * 0.015f, -MaxRollDegrees, MaxRollDegrees);
	SetActorLocationAndRotation(Next, FRotator(0.f, Look.Yaw + Steer, Roll));

	SpinWheels(DeltaSeconds);
	return true;
}

bool ACarEnemy::ReceiveShot_Implementation(const FShotHitInfo& Hit)
{
	if (!IsActive())
	{
		return false;
	}
	float Side = 1.f;
	if (bCrashing || IsTireHit(Hit, Side))
	{
		// タイヤ: 1発で横転させる。転がっている間の命中は音だけ
		if (HitSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, HitSound, Hit.HitLocation, HitSoundVolume, HitSoundPitch);
		}
		if (!bCrashing)
		{
			FlashHit(false);
			StartCrash(Side);
		}
		return true;
	}
	return Super::ReceiveShot_Implementation(Hit);
}

bool ACarEnemy::IsTireHit(const FShotHitInfo& Hit, float& OutSide) const
{
	// 車輪の部品に当たった
	for (const UStaticMeshComponent* Wheel : Wheels)
	{
		if (Hit.HitComponent == Wheel)
		{
			OutSide = Wheel->GetRelativeLocation().Y >= 0.f ? 1.f : -1.f;
			return true;
		}
	}
	// 車体の下の左右の端(前から見てタイヤが並んでいるところ)に当たった
	if (Hit.HitComponent != Body)
	{
		return false;
	}
	const FVector Local = GetActorTransform().InverseTransformPosition(Hit.HitLocation);
	if (Local.Z <= CrashTireHitHeight && FMath::Abs(Local.Y) >= CrashTireMinLateral)
	{
		OutSide = Local.Y >= 0.f ? 1.f : -1.f;
		return true;
	}
	return false;
}

FVector ACarEnemy::GetTireAimLocation() const
{
	// 前(-X)がプレイヤーの方なので、X が小さい方の車輪
	const UStaticMeshComponent* Best = nullptr;
	for (const UStaticMeshComponent* Wheel : Wheels)
	{
		if (!Best || Wheel->GetRelativeLocation().X < Best->GetRelativeLocation().X)
		{
			Best = Wheel;
		}
	}
	return Best ? Best->GetComponentLocation() : GetActorLocation();
}

void ACarEnemy::StartCrash(float Side)
{
	bCrashing = true;
	CrashSide = Side;
	CrashStartTime = GetWorld()->GetTimeSeconds();
	CrashBaseDistance = LastDistance;
	CrashBaseLateral = LastLateral;
	CrashBaseLocation = GetActorLocation();
	CrashBaseYaw = GetActorRotation().Yaw;
	bMoving = false;
	// 撃ってこなくする
	GetWorldTimerManager().ClearTimer(FirstAttackTimer);
	GetWorldTimerManager().ClearTimer(BurstTimer);
	GetWorldTimerManager().ClearTimer(AttackTimer);
	BurstRemaining = 0;
	CancelAttackWarning();
	SetActorTickEnabled(true);
}

void ACarEnemy::UpdateCrash()
{
	const float A = FMath::Clamp(static_cast<float>(GetWorld()->GetTimeSeconds() - CrashStartTime) / CrashDuration, 0.f, 1.f);
	if (A >= 1.f)
	{
		FinishCrash();
		return;
	}
	// だんだん速く転がり、最初に跳ね上がって、あとは路面の上を転がる。後ろへ取り残されながら撃たれた側へ流れる
	const float RollAngle = CrashRollDegrees * FMath::InterpEaseIn(0.f, 1.f, A, 1.6f);
	const float Hop = CrashHopHeight * FMath::Sin(PI * FMath::Min(A * 1.8f, 1.f));
	const float FallBack = CrashFallBack * A * A;
	const float Drift = CrashSideDrift * CrashSide * A;
	const float YawTurn = CrashYawDegrees * CrashSide * A;

	FVector Ground;
	float Yaw = CrashBaseYaw;
	if (const AScrollingScenery* Road = Scenery.Get())
	{
		float RoadYaw = 0.f;
		Road->GetRoadPoint(CrashBaseDistance + FallBack, CrashBaseLateral + Drift, Ground, RoadYaw);
		Yaw = RoadYaw;
	}
	else
	{
		// 道路がないとき: プレイヤーから離れる向きへ下がる
		const FVector Away = (CrashBaseLocation - GetPlayerHeadLocation()).GetSafeNormal2D();
		const FVector SideDir = FRotator(0.f, CrashBaseYaw, 0.f).RotateVector(FVector::RightVector);
		Ground = CrashBaseLocation + Away * FallBack + SideDir * Drift;
	}
	Ground.Z = CurrentActivation.HoldLocation.Z;

	// 車体の中心を軸に転がす(撃たれた側へ倒れる)
	const FRotator Rot(0.f, Yaw + YawTurn, CrashSide * RollAngle);
	const FVector Pivot = FVector(0.f, 0.f, CrashPivotHeight);
	const FVector Location = Ground + FVector(0.f, 0.f, CrashPivotHeight + Hop) - Rot.RotateVector(Pivot);
	SetActorLocationAndRotation(Location, Rot);
}

void ACarEnemy::FinishCrash()
{
	// 爆発して撃破(通常の撃破と同じ演出)。タイヤで倒したので得点は倍率をかける
	const FVector Center = GetActorLocation() + GetActorUpVector() * CrashPivotHeight;
	if (AEnemySpawner* Spawner = CurrentActivation.Spawner.Get())
	{
		Spawner->PlayExplosion(Center, ExplosionColor, ExplosionScale);
	}
	if (USoundBase* Sound = DefeatSound ? DefeatSound.Get() : HitSound.Get())
	{
		UGameplayStatics::PlaySoundAtLocation(this, Sound, Center, DefeatSoundVolume, DefeatSoundPitch);
	}
	bCrashing = false;
	const int32 Score = FMath::RoundToInt(GetStats().BaseScore * CrashScoreMultiplier);
	OnDefeated.Broadcast(this, Score, false);
	DeactivateEnemy();
}

void ACarEnemy::SpinWheels(float DeltaSeconds)
{
	// 車輪を回す(背景が流れているので、止まっていても走っている見た目にする)
	WheelAngle = FMath::Fmod(WheelAngle + WheelSpinDegrees * DeltaSeconds, 360.f);
	for (UStaticMeshComponent* Wheel : Wheels)
	{
		Wheel->SetRelativeRotation(FRotator(0.f, 0.f, 90.f) + FRotator(-WheelAngle, 0.f, 0.f));
	}
}

void ACarEnemy::PerformAttack()
{
	BurstRemaining = BurstCount;
	FireOneShot();
	if (BurstRemaining > 0)
	{
		GetWorldTimerManager().SetTimer(BurstTimer, this, &ACarEnemy::FireOneShot, BurstInterval, true);
	}
}

void ACarEnemy::FireOneShot()
{
	AEnemySpawner* Spawner = CurrentActivation.Spawner.Get();
	if (!Spawner || !IsActive() || BurstRemaining <= 0)
	{
		GetWorldTimerManager().ClearTimer(BurstTimer);
		return;
	}
	const bool bFirst = BurstRemaining == BurstCount;
	--BurstRemaining;
	// 銃身の先から撃つ
	const FVector Start = TurretBarrel->GetComponentLocation() + TurretBarrel->GetUpVector() * 40.f;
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
