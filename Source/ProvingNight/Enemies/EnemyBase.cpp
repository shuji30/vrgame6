#include "Enemies/EnemyBase.h"
#include "Enemies/EnemySpawner.h"
#include "ProvingNight.h"
#include "ProceduralMeshComponent.h"
#include "Camera/CameraComponent.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AEnemyBase::AEnemyBase()
{
	// Tick は移動中とロックオンサイト表示中だけ動かす
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	LockOnRing = CreateDefaultSubobject<UProceduralMeshComponent>(TEXT("LockOnRing"));
	LockOnRing->SetupAttachment(Root);
	LockOnRing->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LockOnRing->SetVisibility(false);
	LockOnRing->CastShadow = false;
	LockOnRing->SetUsingAbsoluteRotation(true);

	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (MatFinder.Succeeded())
	{
		LockOnRing->SetMaterial(0, MatFinder.Object);
	}

	static ConstructorHelpers::FObjectFinder<USoundBase> SoundFinder(TEXT("/Game/XRFramework/Audio/Fire_Cue.Fire_Cue"));
	if (SoundFinder.Succeeded())
	{
		HitSound = SoundFinder.Object;
		WarningSound = SoundFinder.Object;
	}
}

void AEnemyBase::BeginPlay()
{
	Super::BeginPlay();
	BuildRingMesh();
	RingMaterial = LockOnRing->CreateAndSetMaterialInstanceDynamic(0);

	// プールに入るまで隠しておく
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

const FEnemyStats& AEnemyBase::GetStats() const
{
	return EnemyData ? EnemyData->Stats : DefaultStats;
}

void AEnemyBase::ActivateEnemy(const FEnemyActivation& Activation)
{
	CurrentActivation = Activation;
	Health = GetStats().MaxHealth;
	bActive = true;
	bAttackWarning = false;

	SetActorLocation(Activation.SpawnLocation);
	// プレイヤーの方を向く(X が正面)
	const FVector ToPlayer = GetPlayerHeadLocation() - Activation.SpawnLocation;
	SetActorRotation(FRotator(0.f, ToPlayer.Rotation().Yaw, 0.f));

	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	LockOnRing->SetVisibility(false);
	RestoreColor();

	if (GetStats().LifeTime > 0.f)
	{
		GetWorldTimerManager().SetTimer(LifeTimer, this, &AEnemyBase::Retreat, GetStats().LifeTime, false);
	}
	RefreshTickState();
}

void AEnemyBase::DeactivateEnemy()
{
	if (!bActive)
	{
		return;
	}
	bActive = false;
	bAttackWarning = false;
	GetWorldTimerManager().ClearTimer(AttackTimer);
	GetWorldTimerManager().ClearTimer(LifeTimer);
	GetWorldTimerManager().ClearTimer(FlashTimer);
	LockOnRing->SetVisibility(false);
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
	SetActorTickEnabled(false);
	OnDeactivated.Broadcast(this);
}

void AEnemyBase::ClearLifeTime()
{
	GetWorldTimerManager().ClearTimer(LifeTimer);
}

void AEnemyBase::Retreat()
{
	DeactivateEnemy();
}

bool AEnemyBase::ReceiveShot_Implementation(const FShotHitInfo& Hit)
{
	if (!bActive)
	{
		return false;
	}

	const FEnemyStats& Stats = GetStats();
	const bool bWeak = IsWeakpointHit(Hit);
	Health -= Hit.Damage * (bWeak ? Stats.WeakpointDamageMultiplier : 1.f);

	if (Health <= 0.f)
	{
		// 倒したときは命中音を鳴らさず、爆発音と破壊演出だけにする
		if (AEnemySpawner* Spawner = CurrentActivation.Spawner.Get())
		{
			Spawner->PlayExplosion(GetActorLocation(), ExplosionColor, ExplosionScale);
		}
		const int32 Score = FMath::RoundToInt(Stats.BaseScore * (bWeak ? Stats.BullseyeScoreMultiplier : 1.f));
		if (USoundBase* Sound = DefeatSound ? DefeatSound.Get() : HitSound.Get())
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, GetActorLocation(), DefeatSoundVolume, DefeatSoundPitch);
		}
		OnDefeated.Broadcast(this, Score, bWeak);
		DeactivateEnemy();
	}
	else
	{
		if (USoundBase* Sound = (bWeak && WeakpointHitSound) ? WeakpointHitSound.Get() : HitSound.Get())
		{
			UGameplayStatics::PlaySoundAtLocation(this, Sound, Hit.HitLocation, HitSoundVolume, bWeak ? WeakpointHitSoundPitch : HitSoundPitch);
		}
		FlashHit(bWeak);
	}
	return true;
}

FVector AEnemyBase::GetPlayerHeadLocation() const
{
	const AActor* Player = CurrentActivation.Player.Get();
	if (!Player)
	{
		return GetActorLocation() - GetActorForwardVector() * 1000.f;
	}
	if (const UCameraComponent* Camera = Player->FindComponentByClass<UCameraComponent>())
	{
		return Camera->GetComponentLocation();
	}
	return Player->GetActorLocation();
}

void AEnemyBase::ScheduleNextAttack()
{
	const FEnemyStats& Stats = GetStats();
	if (!bActive || Stats.AttackInterval <= 0.f)
	{
		return;
	}
	const float Delay = FMath::Max(0.1f, Stats.AttackInterval + FMath::FRandRange(-Stats.AttackIntervalRandom, Stats.AttackIntervalRandom));
	GetWorldTimerManager().SetTimer(AttackTimer, this, &AEnemyBase::BeginAttackWarning, Delay, false);
}

void AEnemyBase::BeginAttackWarning()
{
	if (!bActive)
	{
		return;
	}
	bAttackWarning = true;
	AttackWarningStart = GetWorld()->GetTimeSeconds();
	LockOnRing->SetVisibility(true);
	UpdateRing();

	// 視界の外なら、その方向から警告音を鳴らす(立体音響)
	if (WarningSound)
	{
		const AActor* Player = CurrentActivation.Player.Get();
		const UCameraComponent* Camera = Player ? Player->FindComponentByClass<UCameraComponent>() : nullptr;
		if (Camera)
		{
			const FVector ToEnemy = (GetActorLocation() - Camera->GetComponentLocation()).GetSafeNormal();
			const float Angle = FMath::RadiansToDegrees(FMath::Acos(FVector::DotProduct(ToEnemy, Camera->GetForwardVector())));
			if (Angle > OffscreenWarningAngle)
			{
				UGameplayStatics::PlaySoundAtLocation(this, WarningSound, GetActorLocation(), WarningSoundVolume, WarningSoundPitch);
			}
		}
	}
	RefreshTickState();
}

void AEnemyBase::CancelAttackWarning()
{
	bAttackWarning = false;
	LockOnRing->SetVisibility(false);
	RefreshTickState();
}

float AEnemyBase::GetAttackWarningAlpha() const
{
	if (!bAttackWarning)
	{
		return -1.f;
	}
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - AttackWarningStart);
	return FMath::Clamp(1.f - Elapsed / FMath::Max(0.1f, GetAttackWarningTime()), 0.f, 1.f);
}

void AEnemyBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const bool bStillMoving = UpdateMovement(DeltaSeconds);

	if (bAttackWarning)
	{
		UpdateRing();
		if (GetAttackWarningAlpha() <= 0.f)
		{
			CancelAttackWarning();
			PerformAttack();
			ScheduleNextAttack();
		}
	}

	if (!bStillMoving && !bAttackWarning)
	{
		SetActorTickEnabled(false);
	}
}

void AEnemyBase::RefreshTickState()
{
	SetActorTickEnabled(bActive);
}

void AEnemyBase::UpdateRing()
{
	const float Remaining = FMath::Max(GetAttackWarningAlpha(), 0.f);
	const float Radius = FMath::Lerp(RingEndRadius, RingStartRadius, Remaining);
	LockOnRing->SetWorldScale3D(FVector(Radius));

	// 輪を常にプレイヤーの方に向ける
	const FVector ToPlayer = GetPlayerHeadLocation() - LockOnRing->GetComponentLocation();
	LockOnRing->SetWorldRotation(ToPlayer.Rotation());

	// 緑 → 黄 → 赤
	const float Danger = 1.f - Remaining;
	const FLinearColor Color = Danger < 0.5f
		? FLinearColor::LerpUsingHSV(RingColorSafe, RingColorMid, Danger * 2.f)
		: FLinearColor::LerpUsingHSV(RingColorMid, RingColorDanger, (Danger - 0.5f) * 2.f);
	if (RingMaterial)
	{
		RingMaterial->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void AEnemyBase::BuildRingMesh()
{
	// 半径1の輪を YZ 平面に作る(X がプレイヤーの方)。裏表の両面
	TArray<FVector> Vertices;
	TArray<int32> Triangles;
	TArray<FVector> Normals;
	const float Inner = 1.f - RingThicknessRatio;
	for (int32 i = 0; i <= RingSegments; ++i)
	{
		const float A = 2.f * PI * i / RingSegments;
		const float C = FMath::Cos(A);
		const float S = FMath::Sin(A);
		Vertices.Add(FVector(0.f, C, S));
		Vertices.Add(FVector(0.f, C * Inner, S * Inner));
		Normals.Add(FVector::ForwardVector);
		Normals.Add(FVector::ForwardVector);
	}
	for (int32 i = 0; i < RingSegments; ++i)
	{
		const int32 O0 = i * 2, I0 = i * 2 + 1, O1 = i * 2 + 2, I1 = i * 2 + 3;
		Triangles.Append({ O0, O1, I0, I0, O1, I1 });
		Triangles.Append({ O0, I0, O1, I0, I1, O1 });
	}
	LockOnRing->CreateMeshSection(0, Vertices, Triangles, Normals, {}, {}, {}, false);
}

void AEnemyBase::FlashHit(bool bWeakpoint)
{
	for (UMaterialInstanceDynamic* Mid : BodyMaterials)
	{
		if (Mid)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), bWeakpoint ? WeakpointFlashColor : HitFlashColor);
		}
	}
	GetWorldTimerManager().SetTimer(FlashTimer, this, &AEnemyBase::RestoreColor, HitFlashDuration, false);
}

void AEnemyBase::RestoreColor()
{
	for (int32 i = 0; i < BodyMaterials.Num(); ++i)
	{
		if (BodyMaterials[i] && BodyBaseColors.IsValidIndex(i))
		{
			BodyMaterials[i]->SetVectorParameterValue(TEXT("Color"), BodyBaseColors[i]);
		}
	}
}
