#include "Weapons/GunBase.h"
#include "Weapons/Magazine.h"
#include "Data/GunDataAsset.h"
#include "Core/Damageable.h"
#include "Core/ShooterGameState.h"
#include "ProvingNight.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "UI/TextStyle.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "DrawDebugHelpers.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// 仮モデルの部品を作る。大きさは cm、位置は RecoilPivot からの相対
	UStaticMeshComponent* MakePart(AActor* Owner, const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Mat,
		const FVector& SizeCm, const FVector& LocationCm, const FRotator& Rotation = FRotator::ZeroRotator)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetMaterial(0, Mat);
		Part->SetRelativeLocationAndRotation(LocationCm, Rotation);
		// BasicShapes の Cube は 100cm
		Part->SetRelativeScale3D(SizeCm / 100.f);
		Part->SetCollisionProfileName(TEXT("NoCollision"));
		Part->SetGenerateOverlapEvents(false);
		Part->CastShadow = false;
		return Part;
	}
}

AGunBase::AGunBase()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UStaticMesh* Cube = CubeFinder.Object;
	UStaticMesh* Sphere = SphereFinder.Object;
	UMaterialInterface* Mat = MatFinder.Object;

	GripPoint = CreateDefaultSubobject<USceneComponent>(TEXT("GripPoint"));
	SetRootComponent(GripPoint);

	RecoilPivot = CreateDefaultSubobject<USceneComponent>(TEXT("RecoilPivot"));
	RecoilPivot->SetupAttachment(GripPoint);

	// 箱で作った仮の銃: 銃身(スライド)と握り。全長約20cm
	SlideMesh = MakePart(this, TEXT("SlideMesh"), RecoilPivot, Cube, Mat, FVector(20.f, 3.f, 4.f), FVector(7.f, 0.f, 3.f));
	GripMesh = MakePart(this, TEXT("GripMesh"), RecoilPivot, Cube, Mat, FVector(3.f, 2.8f, 10.f), FVector(-1.f, 0.f, -3.5f), FRotator(-15.f, 0.f, 0.f));
	FrontSightMesh = MakePart(this, TEXT("FrontSightMesh"), RecoilPivot, Cube, Mat, FVector(0.4f, 0.4f, 0.8f), FVector(16.f, 0.f, 5.4f));
	RearSightMesh = MakePart(this, TEXT("RearSightMesh"), RecoilPivot, Cube, Mat, FVector(0.4f, 1.6f, 0.8f), FVector(-2.f, 0.f, 5.4f));

	Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(RecoilPivot);
	Muzzle->SetRelativeLocation(FVector(17.5f, 0.f, 3.f));

	MagWell = CreateDefaultSubobject<USceneComponent>(TEXT("MagWell"));
	MagWell->SetupAttachment(RecoilPivot);
	MagWell->SetRelativeLocationAndRotation(FVector(-1.5f, 0.f, -5.f), FRotator(-15.f, 0.f, 0.f));

	SupportGrip = CreateDefaultSubobject<USceneComponent>(TEXT("SupportGrip"));
	SupportGrip->SetupAttachment(RecoilPivot);
	SupportGrip->SetRelativeLocation(FVector(-2.f, 0.f, -9.f));

	MuzzleFlashMesh = MakePart(this, TEXT("MuzzleFlashMesh"), Muzzle, Sphere, Mat, FVector(4.f, 4.f, 4.f), FVector(2.f, 0.f, 0.f));
	MuzzleFlashMesh->SetVisibility(false);

	MuzzleFlashLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("MuzzleFlashLight"));
	MuzzleFlashLight->SetupAttachment(Muzzle);
	MuzzleFlashLight->SetRelativeLocation(FVector(5.f, 0.f, 0.f));
	MuzzleFlashLight->SetIntensity(0.f);
	MuzzleFlashLight->SetAttenuationRadius(300.f);
	MuzzleFlashLight->SetLightColor(FLinearColor(1.f, 0.6f, 0.25f));
	MuzzleFlashLight->SetCastShadows(false);
	MuzzleFlashLight->SetVisibility(false);

	// 残弾表示: 銃の後ろ上に、撃つ人の目の方を向けて置く
	AmmoText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("AmmoText"));
	AmmoText->SetupAttachment(RecoilPivot);
	AmmoText->SetRelativeLocationAndRotation(FVector(-3.5f, 0.f, 6.f), FRotator(15.f, 180.f, 0.f));
	AmmoText->SetHorizontalAlignment(EHTA_Center);
	AmmoText->SetVerticalAlignment(EVRTA_TextBottom);
	AmmoText->SetWorldSize(2.5f);
	AmmoText->SetTextRenderColor(FColor(0, 220, 255));
	AmmoText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TextStyle::ApplyUnlit(AmmoText);

	MagazineClass = AMagazine::StaticClass();
}

void AGunBase::BeginPlay()
{
	Super::BeginPlay();

	HomeTransform = GetActorTransform();

	auto Paint = [](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		if (UMaterialInstanceDynamic* Mid = Part->CreateAndSetMaterialInstanceDynamic(0))
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
		}
	};
	Paint(SlideMesh, BodyColor);
	Paint(GripMesh, BodyColor);
	Paint(FrontSightMesh, AccentColor);
	Paint(RearSightMesh, AccentColor);
	Paint(MuzzleFlashMesh, FLinearColor(1.f, 0.55f, 0.15f));

	// 最初の1本を挿しておく
	if (MagazineClass)
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AMagazine* Mag = GetWorld()->SpawnActor<AMagazine>(MagazineClass, MagWell->GetComponentTransform(), Params))
		{
			Mag->Refill(GetMagazineSize());
			InsertMagazine(Mag);
		}
	}
	UpdateAmmoText();
}

const UGunDataAsset* AGunBase::GetData() const
{
	return GunData ? GunData.Get() : GetDefault<UGunDataAsset>();
}

int32 AGunBase::GetMagazineSize() const
{
	return GetData()->MagazineSize;
}

int32 AGunBase::GetAmmo() const
{
	return CurrentMagazine ? CurrentMagazine->GetAmmo() : 0;
}

FVector AGunBase::GetMagWellLocation() const
{
	return MagWell->GetComponentLocation();
}

FVector AGunBase::GetSupportGripLocation() const
{
	return SupportGrip->GetComponentLocation();
}

void AGunBase::Grab(USceneComponent* Hand, EControllerHand InHand, bool bUseHandGrip)
{
	if (!Hand)
	{
		return;
	}
	HeldBy = Hand;
	HeldHand = InHand;
	AttachToComponent(Hand, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	// 握る位置と向きが手に重なるよう、その逆変換を手からの相対位置にする
	SetActorRelativeTransform(bUseHandGrip ? FTransform(HandGripRotation, HandGripLocation).Inverse() : FTransform::Identity);
	PlayHaptic(GetData()->DryFireHapticAmplitude, GetData()->FireHapticDuration);
	OnGrabbed.Broadcast(this);
}

void AGunBase::Release()
{
	StopHaptic();
	HeldBy = nullptr;
	bTwoHanded = false;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	// 落として見失わないよう、置き場所に戻す
	SetActorTransform(HomeTransform);
}

void AGunBase::SetTwoHanded(bool bInTwoHanded)
{
	bTwoHanded = bInTwoHanded;
}

void AGunBase::Fire()
{
	const UGunDataAsset* Data = GetData();
	UWorld* World = GetWorld();
	const double Now = World->GetTimeSeconds();

	// 発射間隔は経過時間で判定する
	if (Now - LastFireTime < Data->FireInterval)
	{
		return;
	}
	LastFireTime = Now;

	AShooterGameState* GameState = World->GetGameState<AShooterGameState>();

	// 弾切れ: 空撃ち音と弱い振動
	if (!CurrentMagazine || !CurrentMagazine->HasAmmo())
	{
		if (Data->DryFireSound)
		{
			UGameplayStatics::PlaySoundAtLocation(this, Data->DryFireSound, Muzzle->GetComponentLocation(), Data->DryFireVolume, Data->DryFirePitch);
		}
		PlayHaptic(Data->DryFireHapticAmplitude, Data->FireHapticDuration);
		return;
	}

	CurrentMagazine->ConsumeRound();

	const float Multiplier = bTwoHanded ? Data->TwoHandedMultiplier : 1.f;
	const FVector Start = Muzzle->GetComponentLocation();
	const FVector Direction = Muzzle->GetForwardVector();

	bool bAnyHit = false;
	for (int32 i = 0; i < Data->PelletsPerShot; ++i)
	{
		TraceShot(Start, Direction, Data->SpreadDegrees * Multiplier, Data->Damage, bAnyHit);
	}

	if (GameState)
	{
		GameState->RegisterShot(bAnyHit);
	}

	// 手応え: 銃声・マズルフラッシュ・反動・振動
	if (Data->FireSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, Data->FireSound, Start);
	}
	MuzzleFlashMesh->SetVisibility(true);
	MuzzleFlashLight->SetVisibility(true);
	MuzzleFlashLight->SetIntensity(MuzzleFlashIntensity);
	World->GetTimerManager().SetTimer(FlashTimer, this, &AGunBase::HideMuzzleFlash, Data->MuzzleFlashDuration, false);

	StartRecoil();
	PlayHaptic(Data->FireHapticAmplitude, Data->FireHapticDuration);
	UpdateAmmoText();
}

void AGunBase::TraceShot(const FVector& Start, const FVector& Direction, float SpreadDegrees, float Damage, bool& bOutAnyHit)
{
	const FVector ShotDir = SpreadDegrees > 0.f
		? FMath::VRandCone(Direction, FMath::DegreesToRadians(SpreadDegrees))
		: Direction;
	const FVector End = Start + ShotDir * GetData()->Range;

	FCollisionQueryParams Params(SCENE_QUERY_STAT(GunTrace), true, this);
	Params.AddIgnoredActor(GetOwner());
	if (CurrentMagazine)
	{
		Params.AddIgnoredActor(CurrentMagazine);
	}
	if (const APawn* OwnerPawn = Cast<APawn>(GetAttachParentActor()))
	{
		Params.AddIgnoredActor(OwnerPawn);
	}

	FHitResult Hit;
	const bool bHit = GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);

	if (bDrawDebugTrace)
	{
		DrawDebugLine(GetWorld(), Start, bHit ? Hit.ImpactPoint : End, bHit ? FColor::Red : FColor::Cyan, false, DebugTraceDuration, 0, 0.3f);
	}

	if (!bHit || !Hit.GetActor())
	{
		return;
	}

	AActor* HitActor = Hit.GetActor();
	if (HitActor->GetClass()->ImplementsInterface(UDamageable::StaticClass()))
	{
		FShotHitInfo Info;
		Info.Damage = Damage;
		Info.HitLocation = Hit.ImpactPoint;
		Info.ShotDirection = ShotDir;
		Info.HitComponent = Hit.GetComponent();
		Info.DamageCauser = this;
		if (IDamageable::Execute_ReceiveShot(HitActor, Info))
		{
			bOutAnyHit = true;
		}
	}
}

void AGunBase::EjectMagazine()
{
	if (!CurrentMagazine)
	{
		return;
	}
	AMagazine* Mag = CurrentMagazine;
	CurrentMagazine = nullptr;
	Mag->Drop();
	UpdateAmmoText();
}

bool AGunBase::InsertMagazine(AMagazine* Magazine)
{
	if (!Magazine || CurrentMagazine)
	{
		return false;
	}
	CurrentMagazine = Magazine;
	Magazine->SetOwner(this);
	Magazine->AttachToGun(MagWell);
	UpdateAmmoText();
	if (IsHeld())
	{
		PlayHaptic(GetData()->DryFireHapticAmplitude, GetData()->FireHapticDuration);
	}
	return true;
}

void AGunBase::UpdateAmmoText()
{
	if (!CurrentMagazine)
	{
		AmmoText->SetText(FText::FromString(TEXT("--")));
		AmmoText->SetTextRenderColor(FColor(255, 80, 40));
		return;
	}
	const int32 Ammo = CurrentMagazine->GetAmmo();
	AmmoText->SetText(FText::AsNumber(Ammo));
	AmmoText->SetTextRenderColor(Ammo > 0 ? FColor(0, 220, 255) : FColor(255, 80, 40));
}

void AGunBase::PlayHaptic(float Amplitude, float Duration)
{
	if (!HeldBy)
	{
		return;
	}
	const APawn* OwnerPawn = Cast<APawn>(GetAttachParentActor());
	APlayerController* PC = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr;
	if (!PC)
	{
		return;
	}
	PC->SetHapticsByValue(GetData()->HapticFrequency, Amplitude, HeldHand);
	GetWorld()->GetTimerManager().SetTimer(HapticTimer, this, &AGunBase::StopHaptic, Duration, false);
}

void AGunBase::StopHaptic()
{
	const APawn* OwnerPawn = Cast<APawn>(GetAttachParentActor());
	if (APlayerController* PC = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr)
	{
		PC->SetHapticsByValue(0.f, 0.f, HeldHand);
	}
}

void AGunBase::StartRecoil()
{
	const UGunDataAsset* Data = GetData();
	CurrentRecoilPitch = Data->RecoilPitchDegrees * (bTwoHanded ? Data->TwoHandedMultiplier : 1.f);
	RecoilStartTime = GetWorld()->GetTimeSeconds();
	RecoilPivot->SetRelativeRotation(FRotator(CurrentRecoilPitch, 0.f, 0.f));
	GetWorld()->GetTimerManager().SetTimer(RecoilTimer, this, &AGunBase::UpdateRecoil, RecoilUpdateInterval, true);
}

void AGunBase::UpdateRecoil()
{
	// 経過時間から戻り具合を出す(フレーム数に依存しない)
	const float Alpha = FMath::Clamp(static_cast<float>((GetWorld()->GetTimeSeconds() - RecoilStartTime) / GetData()->RecoilRecoverTime), 0.f, 1.f);
	const float Pitch = FMath::InterpEaseOut(CurrentRecoilPitch, 0.f, Alpha, 2.f);
	RecoilPivot->SetRelativeRotation(FRotator(Pitch, 0.f, 0.f));
	if (Alpha >= 1.f)
	{
		GetWorld()->GetTimerManager().ClearTimer(RecoilTimer);
	}
}

void AGunBase::HideMuzzleFlash()
{
	MuzzleFlashMesh->SetVisibility(false);
	MuzzleFlashLight->SetVisibility(false);
	MuzzleFlashLight->SetIntensity(0.f);
}
