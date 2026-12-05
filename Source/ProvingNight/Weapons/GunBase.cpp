#include "Weapons/GunBase.h"
#include "Weapons/Magazine.h"
#include "Weapons/Casing.h"
#include "Haptics/HapticFeedbackEffect_Curve.h"
#include "Core/SettingsSubsystem.h"
#include "Data/GunDataAsset.h"
#include "Core/Damageable.h"
#include "Core/ShooterGameState.h"
#include "ProvingNight.h"
#include "Components/StaticMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/TextRenderComponent.h"
#include "UI/TextStyle.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "DrawDebugHelpers.h"
#include "Weapons/Missile.h"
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

	TriggerMesh = MakePart(this, TEXT("TriggerMesh"), RecoilPivot, nullptr, nullptr, FVector(100.f), FVector::ZeroVector);
	TriggerMesh->SetVisibility(false);

	Muzzle = CreateDefaultSubobject<USceneComponent>(TEXT("Muzzle"));
	Muzzle->SetupAttachment(RecoilPivot);
	Muzzle->SetRelativeLocation(FVector(17.5f, 0.f, 3.f));

	MagWell = CreateDefaultSubobject<USceneComponent>(TEXT("MagWell"));
	MagWell->SetupAttachment(RecoilPivot);
	MagWell->SetRelativeLocationAndRotation(FVector(-1.5f, 0.f, -5.f), FRotator(-15.f, 0.f, 0.f));

	EjectPort = CreateDefaultSubobject<USceneComponent>(TEXT("EjectPort"));
	EjectPort->SetupAttachment(RecoilPivot);
	EjectPort->SetRelativeLocation(FVector(8.f, 1.6f, 4.f));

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

	// 弾の軌跡と着弾の光。撃つたびにワールド座標で置き直すので、銃の動きには付いていかない
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	TracerMesh = MakePart(this, TEXT("TracerMesh"), RecoilPivot, CylinderFinder.Object, Mat, FVector(100.f), FVector::ZeroVector);

	// ミサイルの発射器: 銃の上の薄い台に、先の尖った小さなミサイルを3本並べる。後ろに撃てるかを示すランプ。
	// 位置は BeginPlay で MissilePodLocation に合わせる(台の中心)
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeFinder(TEXT("/Engine/BasicShapes/Cone.Cone"));
	MissilePod = MakePart(this, TEXT("MissilePod"), RecoilPivot, Cube, Mat, FVector(9.f, 4.4f, 0.6f), FVector(0.f, 0.f, 11.f));
	MissileLamp = MakePart(this, TEXT("MissileLamp"), RecoilPivot, Sphere, Mat, FVector(1.2f, 1.2f, 1.2f), FVector(-5.f, 0.f, 11.6f));
	for (int32 i = 0; i < 3; ++i)
	{
		// 台はスケールが掛かっているので、ミサイルは台ではなく RecoilPivot に付け、BeginPlay で台の上へ並べる
		const float Y = (i - 1) * 1.45f;
		// 円柱と円錐は高さ方向(Z)が長さ。Pitch -90 で +Z を前(+X)へ向ける
		RackMissileBodies.Add(MakePart(this, *FString::Printf(TEXT("RackMissileBody%d"), i), RecoilPivot, CylinderFinder.Object, Mat,
			FVector(1.3f, 1.3f, 8.f), FVector(0.f, Y, 12.f), FRotator(-90.f, 0.f, 0.f)));
		RackMissileNoses.Add(MakePart(this, *FString::Printf(TEXT("RackMissileNose%d"), i), RecoilPivot, ConeFinder.Object, Mat,
			FVector(1.3f, 1.3f, 2.6f), FVector(5.3f, Y, 12.f), FRotator(-90.f, 0.f, 0.f)));
		// 尾翼: 薄い板2枚を ±45° に傾けて X 字の4枚羽にする(隣のミサイルや台に当たらない幅)
		for (int32 f = 0; f < 2; ++f)
		{
			RackMissileFins.Add(MakePart(this, *FString::Printf(TEXT("RackMissileFin%d_%d"), i, f), RecoilPivot, Cube, Mat,
				FVector(1.8f, 2.f, 0.15f), FVector(-3.2f, Y, 12.f), FRotator(0.f, 0.f, f == 0 ? 45.f : -45.f)));
		}
	}
	MissileLamp->SetUsingAbsoluteScale(true);
	MissileLamp->SetWorldScale3D(FVector(0.012f));
	MissileClass = AMissile::StaticClass();
	TracerMesh->SetUsingAbsoluteLocation(true);
	TracerMesh->SetUsingAbsoluteRotation(true);
	TracerMesh->SetUsingAbsoluteScale(true);
	TracerMesh->SetVisibility(false);
	ImpactMesh = MakePart(this, TEXT("ImpactMesh"), RecoilPivot, Sphere, Mat, FVector(100.f), FVector::ZeroVector);
	ImpactMesh->SetUsingAbsoluteLocation(true);
	ImpactMesh->SetUsingAbsoluteRotation(true);
	ImpactMesh->SetUsingAbsoluteScale(true);
	ImpactMesh->SetVisibility(false);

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
	CasingClass = ACasing::StaticClass();
}

void AGunBase::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	ApplyMeshAssets();
}

void AGunBase::ApplyMeshAssets()
{
	if (!UsesMeshAssets())
	{
		return;
	}
	// モデルの部品は原点が銃の原点なので、位置・回転・大きさはそのまま
	auto SetPart = [](UStaticMeshComponent* Part, UStaticMesh* Mesh)
	{
		Part->SetStaticMesh(Mesh);
		Part->EmptyOverrideMaterials();
		Part->SetRelativeTransform(FTransform::Identity);
		Part->SetVisibility(Mesh != nullptr);
	};
	SetPart(GripMesh, FrameMeshAsset);
	GripMesh->SetRelativeTransform(FrameMeshTransform);
	SetPart(SlideMesh, SlideMeshAsset);
	SetPart(TriggerMesh, TriggerMeshAsset);
	FrontSightMesh->SetVisibility(false);
	RearSightMesh->SetVisibility(false);

	if (bUseManualPoints)
	{
		// ソケットのないモデル: 位置を値で決める
		Muzzle->SetRelativeLocationAndRotation(ManualMuzzleLocation, FRotator::ZeroRotator);
		MagWell->SetRelativeLocationAndRotation(ManualMagWellLocation, FRotator::ZeroRotator);
		SupportGrip->SetRelativeLocationAndRotation(ManualSupportGripLocation, FRotator::ZeroRotator);
		EjectPort->SetRelativeLocationAndRotation(ManualEjectPortLocation, FRotator::ZeroRotator);
		AmmoText->SetRelativeLocation(ManualAmmoDisplayLocation);
		return;
	}

	// 銃口などの位置はモデルのソケットから取る
	auto FromSocket = [this](USceneComponent* Target, FName SocketName, const FVector& Offset)
	{
		if (const UStaticMeshSocket* Socket = FrameMeshAsset->FindSocket(SocketName))
		{
			// 位置だけ使う。Blender の FBX 書き出しは空オブジェクトに軸変換の回転(90°)を付けるため、
			// その回転をそのまま使うとマガジンが横向きに刺さる。ソケットはどれも銃と同じ向き(X が銃口)で作る
			Target->SetRelativeLocationAndRotation(Socket->RelativeLocation + Offset, FRotator::ZeroRotator);
		}
		else
		{
			UE_LOG(LogProvingNight, Warning, TEXT("%s: ソケット %s がモデルにない"), *GetName(), *SocketName.ToString());
		}
	};
	FromSocket(Muzzle, TEXT("Muzzle"), FVector::ZeroVector);
	FromSocket(MagWell, TEXT("MagazineWell"), FVector::ZeroVector);
	FromSocket(SupportGrip, TEXT("ForeGrip"), FVector::ZeroVector);
	FromSocket(EjectPort, TEXT("EjectPort"), FVector::ZeroVector);
	if (const UStaticMeshSocket* Socket = FrameMeshAsset->FindSocket(TEXT("AmmoDisplay")))
	{
		// 向きは撃つ人の目に向けたまま、位置だけソケットに合わせる
		AmmoText->SetRelativeLocation(Socket->RelativeLocation + AmmoTextSocketOffset);
	}
}

void AGunBase::BeginPlay()
{
	Super::BeginPlay();

	HomeTransform = GetActorTransform();
	ApplyMeshAssets();
	SlideRestLocation = SlideMesh->GetRelativeLocation();

	// ミサイルの発射器を銃のモデルの上へ置き、撃つミサイルを先に作っておく(使い回す)
	MissilePod->SetRelativeLocation(MissilePodLocation);
	MissileLamp->SetRelativeLocation(MissilePodLocation + FVector(-5.f, 0.f, 0.6f));
	for (int32 i = 0; i < RackMissileBodies.Num(); ++i)
	{
		// 台の上(厚さ 0.6cm + 半径 0.65cm)に並べる。胴体は長さ 8cm、先端はその前
		const FVector Base = MissilePodLocation + FVector(0.5f, (i - 1) * 1.45f, 0.95f);
		RackMissileBodies[i]->SetRelativeLocation(Base);
		RackMissileNoses[i]->SetRelativeLocation(Base + FVector(5.3f, 0.f, 0.f));
		for (int32 f = 0; f < 2; ++f)
		{
			UStaticMeshComponent* Fin = RackMissileFins[i * 2 + f];
			Fin->SetRelativeLocation(Base + FVector(-3.2f, 0.f, 0.f));
			if (UMaterialInstanceDynamic* FinMid = Fin->CreateAndSetMaterialInstanceDynamic(0))
			{
				FinMid->SetVectorParameterValue(TEXT("Color"), MissileNoseColor);
			}
		}
		if (UMaterialInstanceDynamic* BodyMid = RackMissileBodies[i]->CreateAndSetMaterialInstanceDynamic(0))
		{
			BodyMid->SetVectorParameterValue(TEXT("Color"), MissileBodyColor);
		}
		if (UMaterialInstanceDynamic* NoseMid = RackMissileNoses[i]->CreateAndSetMaterialInstanceDynamic(0))
		{
			NoseMid->SetVectorParameterValue(TEXT("Color"), MissileNoseColor);
		}
	}
	if (TracerMaterial)
	{
		MissileLamp->SetMaterial(0, TracerMaterial);
	}
	MissileLampMid = MissileLamp->CreateAndSetMaterialInstanceDynamic(0);
	if (UMaterialInstanceDynamic* PodMid = MissilePod->CreateAndSetMaterialInstanceDynamic(0))
	{
		PodMid->SetVectorParameterValue(TEXT("Color"), MissileRailColor);
	}
	bMissileReady = true;
	UpdateMissileLamp();
	if (!bHasMissiles)
	{
		// ミサイルを載せない銃(特殊武器): 発射器ごと隠す
		bMissileReady = false;
		MissilePod->SetVisibility(false);
		MissileLamp->SetVisibility(false);
		for (UStaticMeshComponent* Part : RackMissileBodies) { Part->SetVisibility(false); }
		for (UStaticMeshComponent* Part : RackMissileNoses) { Part->SetVisibility(false); }
		for (UStaticMeshComponent* Part : RackMissileFins) { Part->SetVisibility(false); }
	}
	if (MissileClass && bHasMissiles)
	{
		FActorSpawnParameters MissileParams;
		MissileParams.Owner = this;
		MissileParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (int32 i = 0; i < MissileCount; ++i)
		{
			if (AMissile* Missile = GetWorld()->SpawnActor<AMissile>(MissileClass, GetActorTransform(), MissileParams))
			{
				MissilePool.Add(Missile);
				// 噴射の光は弾の軌跡と同じ材質(ミサイル側で材質を固定で読み込むと、材質を作り直すスクリプトが落ちる)
				Missile->SetFlameMaterial(TracerMaterial);
			}
		}
	}

	// 薬莢を先に作っておき、撃つたびに古いものから使い回す
	if (CasingClass)
	{
		FActorSpawnParameters CasingParams;
		CasingParams.Owner = this;
		CasingParams.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		for (int32 i = 0; i < CasingPoolSize; ++i)
		{
			if (ACasing* Casing = GetWorld()->SpawnActor<ACasing>(CasingClass, GetActorTransform(), CasingParams))
			{
				CasingPool.Add(Casing);
			}
		}
	}

	auto Paint = [](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		if (UMaterialInstanceDynamic* Mid = Part->CreateAndSetMaterialInstanceDynamic(0))
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
		}
	};
	if (!UsesMeshAssets())
	{
		Paint(SlideMesh, BodyColor);
		Paint(GripMesh, BodyColor);
		Paint(FrontSightMesh, AccentColor);
		Paint(RearSightMesh, AccentColor);
	}
	Paint(MuzzleFlashMesh, FLinearColor(1.f, 0.55f, 0.15f));
	if (TracerMaterial)
	{
		TracerMesh->SetMaterial(0, TracerMaterial);
		ImpactMesh->SetMaterial(0, TracerMaterial);
	}
	Paint(TracerMesh, TracerColor);
	Paint(ImpactMesh, TracerColor);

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

void AGunBase::StartTrigger()
{
	Fire();
	const UGunDataAsset* Data = GetData();
	if (Data && Data->bAutomatic && Data->FireInterval > 0.f)
	{
		// 連射: 引いている間、発射間隔ごとに撃つ(発射間隔の判定は Fire の中で経過時間で行う)
		GetWorldTimerManager().SetTimer(AutoFireTimer, this, &AGunBase::Fire, Data->FireInterval, true);
	}
}

void AGunBase::StopTrigger()
{
	GetWorldTimerManager().ClearTimer(AutoFireTimer);
}

void AGunBase::Destroyed()
{
	// 特殊武器は失うと消すので、挿したマガジンや薬莢、ミサイルも一緒に消す
	if (CurrentMagazine)
	{
		CurrentMagazine->Destroy();
	}
	for (ACasing* Casing : CasingPool)
	{
		if (Casing)
		{
			Casing->Destroy();
		}
	}
	for (AMissile* Missile : MissilePool)
	{
		if (Missile)
		{
			Missile->Destroy();
		}
	}
	Super::Destroyed();
}

void AGunBase::Release()
{
	StopTrigger();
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

	// 発射間隔は経過時間で判定する(連射のタイマーの誤差で落ちないよう、5% の余裕を持たせる)
	if (Now - LastFireTime < Data->FireInterval * 0.95f)
	{
		return;
	}
	LastFireTime = Now;

	AShooterGameState* GameState = World->GetGameState<AShooterGameState>();

	// 弾切れ: 空撃ち音と弱い振動。特殊武器は空撃ちせず、手から消える(撃ち切ったときに予約済み)
	if (!CurrentMagazine || !CurrentMagazine->HasAmmo())
	{
		if (bSpecialWeapon)
		{
			StopTrigger();
			return;
		}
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
	bTracerShownThisShot = false;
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
	EjectCasing();
	PlayHaptic(Data->FireHapticAmplitude, Data->FireHapticDuration);
	UpdateAmmoText();

	// 特殊武器を撃ち切った: 少し待って(最後の1発の演出を見せて)から持ち主に知らせる
	if (bSpecialWeapon && GetAmmo() <= 0)
	{
		StopTrigger();
		GetWorldTimerManager().SetTimer(DepleteTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			OnDepleted.Broadcast(this);
		}), FMath::Max(0.01f, DepleteDelay), false);
	}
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
	const float BulletRadius = GetData()->BulletRadius;
	const bool bHit = BulletRadius > 0.f
		? GetWorld()->SweepSingleByChannel(Hit, Start, End, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(BulletRadius), Params)
		: GetWorld()->LineTraceSingleByChannel(Hit, Start, End, ECC_Visibility, Params);

	// 軌跡は1発目の弾だけ出す(散弾でも線は1本)
	if (!bTracerShownThisShot)
	{
		bTracerShownThisShot = true;
		ShowTracer(Start, bHit ? FVector(Hit.ImpactPoint) : Start + ShotDir * FMath::Min(TracerMissLength, GetData()->Range), bHit);
	}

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
	Mag->SetActorHiddenInGame(false);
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
	Magazine->SetActorHiddenInGame(bHideInsertedMagazine);
	// 手に持っているときだけ鳴らす(ゲーム開始時に最初の1本を挿すときは鳴らさない)
	if (HeldBy && GetData()->ReloadSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, GetData()->ReloadSound, MagWell->GetComponentLocation(), GetData()->ReloadVolume);
	}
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

FTransform AGunBase::GetMuzzleTransform() const
{
	return Muzzle->GetComponentTransform();
}

void AGunBase::PlayHaptic(float Amplitude, float Duration)
{
	if (!HeldBy)
	{
		return;
	}
	// 設定で振動を切っていたら鳴らさない(設計書 12章)
	if (const USettingsSubsystem* Settings = USettingsSubsystem::Get(this); Settings && !Settings->GetSettings().bHaptics)
	{
		return;
	}
	const APawn* OwnerPawn = Cast<APawn>(GetAttachParentActor());
	APlayerController* PC = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr;
	if (!PC)
	{
		return;
	}
	// OpenXR は1回の指示でごく短い振動しか出さないので、毎フレーム送り直してくれる振動エフェクトで鳴らす。
	// 振幅 1 の曲線を長さごとに1つ作って使い回し、強さは再生時の倍率で変える
	TObjectPtr<UHapticFeedbackEffect_Curve>& Effect = HapticEffects.FindOrAdd(Duration);
	if (!Effect)
	{
		Effect = NewObject<UHapticFeedbackEffect_Curve>(this);
		FRichCurve* AmpCurve = Effect->HapticDetails.Amplitude.GetRichCurve();
		AmpCurve->AddKey(0.f, 1.f);
		AmpCurve->AddKey(Duration, 1.f);
		FRichCurve* FreqCurve = Effect->HapticDetails.Frequency.GetRichCurve();
		FreqCurve->AddKey(0.f, GetData()->HapticFrequency);
		FreqCurve->AddKey(Duration, GetData()->HapticFrequency);
	}
	PC->PlayHapticEffect(Effect, HeldHand, Amplitude, false);
}

void AGunBase::StopHaptic()
{
	const APawn* OwnerPawn = Cast<APawn>(GetAttachParentActor());
	if (APlayerController* PC = OwnerPawn ? Cast<APlayerController>(OwnerPawn->GetController()) : nullptr)
	{
		PC->StopHapticEffect(HeldHand);
	}
}

void AGunBase::StartRecoil()
{
	const UGunDataAsset* Data = GetData();
	CurrentRecoilPitch = Data->RecoilPitchDegrees * (bTwoHanded ? Data->TwoHandedMultiplier : 1.f);
	RecoilStartTime = GetWorld()->GetTimeSeconds();
	CurrentRecoilKick = Data->RecoilKickBackCm * (bTwoHanded ? Data->TwoHandedMultiplier : 1.f);
	RecoilPivot->SetRelativeLocationAndRotation(FVector(-CurrentRecoilKick, 0.f, 0.f), FRotator(CurrentRecoilPitch, 0.f, 0.f));
	GetWorld()->GetTimerManager().SetTimer(RecoilTimer, this, &AGunBase::UpdateRecoil, RecoilUpdateInterval, true);
}

void AGunBase::UpdateRecoil()
{
	// 経過時間から戻り具合を出す(フレーム数に依存しない)
	const float Alpha = FMath::Clamp(static_cast<float>((GetWorld()->GetTimeSeconds() - RecoilStartTime) / GetData()->RecoilRecoverTime), 0.f, 1.f);
	const float Pitch = FMath::InterpEaseOut(CurrentRecoilPitch, 0.f, Alpha, 2.f);
	const float Kick = FMath::InterpEaseOut(CurrentRecoilKick, 0.f, Alpha, 2.f);
	RecoilPivot->SetRelativeLocationAndRotation(FVector(-Kick, 0.f, 0.f), FRotator(Pitch, 0.f, 0.f));

	// スライド: すばやく後ろへ下がり、少し遅れて元の位置へ戻る
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - RecoilStartTime);
	const float SlideAmount = Elapsed < SlideBackTime
		? Elapsed / SlideBackTime
		: 1.f - FMath::Clamp((Elapsed - SlideBackTime) / SlideReturnTime, 0.f, 1.f);
	SlideMesh->SetRelativeLocation(SlideRestLocation - FVector(SlideTravel * SlideAmount, 0.f, 0.f));
	const bool bSlideDone = Elapsed >= SlideBackTime + SlideReturnTime;

	if (Alpha >= 1.f && bSlideDone)
	{
		GetWorld()->GetTimerManager().ClearTimer(RecoilTimer);
	}
}

void AGunBase::ShowTracer(const FVector& Start, const FVector& End, bool bHit)
{
	const FVector Delta = End - Start;
	const float Length = Delta.Size();
	if (Length > KINDA_SMALL_NUMBER)
	{
		// BasicShapes の Cylinder は高さ 100cm で Z 向き。中点に置いて Z を射線に合わせる
		TracerMesh->SetWorldLocationAndRotation(Start + Delta * 0.5f, FRotationMatrix::MakeFromZ(Delta / Length).Rotator());
		TracerMesh->SetWorldScale3D(FVector(TracerWidth / 100.f, TracerWidth / 100.f, Length / 100.f));
		TracerMesh->SetVisibility(true);
		GetWorldTimerManager().SetTimer(TracerTimer, this, &AGunBase::HideTracer, TracerDuration, false);
	}
	if (bHit)
	{
		ImpactMesh->SetWorldLocation(End);
		ImpactMesh->SetWorldScale3D(FVector(ImpactSize / 100.f));
		ImpactMesh->SetVisibility(true);
		GetWorldTimerManager().SetTimer(ImpactTimer, this, &AGunBase::HideImpact, ImpactDuration, false);
	}
}

void AGunBase::EjectCasing()
{
	if (CasingPool.Num() == 0)
	{
		return;
	}
	ACasing* Casing = CasingPool[NextCasing];
	NextCasing = (NextCasing + 1) % CasingPool.Num();
	if (!Casing)
	{
		return;
	}
	const FTransform Port = EjectPort->GetComponentTransform();
	const FVector Velocity = Port.TransformVectorNoScale(CasingEjectVelocity) + FMath::VRand() * CasingEjectRandom;
	const FVector Spin(FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f));
	Casing->Launch(Port, Velocity, Spin * CasingSpinDegrees);
}

void AGunBase::HideTracer()
{
	TracerMesh->SetVisibility(false);
}

void AGunBase::HideImpact()
{
	ImpactMesh->SetVisibility(false);
}

void AGunBase::HideMuzzleFlash()
{
	MuzzleFlashMesh->SetVisibility(false);
	MuzzleFlashLight->SetVisibility(false);
	MuzzleFlashLight->SetIntensity(0.f);
}

// ---------- ミサイル(設計書 3章) ----------

bool AGunBase::FireMissiles()
{
	if (!bHasMissiles || !bMissileReady || MissilePool.Num() == 0)
	{
		return false;
	}
	// 散弾のように散らばる向きを決める: 1発目は正面、残りは円すいの縁の近くに、ぐるりと並べて少しずらす
	PendingMissileOffsets.Reset();
	const int32 Count = FMath::Min(MissileCount, MissilePool.Num());
	for (int32 i = 0; i < Count; ++i)
	{
		if (i == 0)
		{
			PendingMissileOffsets.Add(FRotator::ZeroRotator);
			continue;
		}
		const float Around = (360.f / (Count - 1)) * (i - 1) + FMath::FRandRange(-20.f, 20.f);
		const float Out = MissileSpreadDegrees * FMath::FRandRange(0.6f, 1.f);
		const float Rad = FMath::DegreesToRadians(Around);
		PendingMissileOffsets.Add(FRotator(Out * FMath::Sin(Rad), Out * FMath::Cos(Rad), 0.f));
	}
	bMissileReady = false;
	UpdateMissileLamp();
	if (MissileLaunchSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, MissileLaunchSound, MissilePod->GetComponentLocation(), MissileLaunchVolume);
	}
	PlayHaptic(MissileHapticAmplitude, MissileHapticDuration);
	LaunchNextMissile();
	if (PendingMissileOffsets.Num() > 0)
	{
		GetWorldTimerManager().SetTimer(MissileLaunchTimer, this, &AGunBase::LaunchNextMissile, MissileLaunchInterval, true);
	}
	GetWorldTimerManager().SetTimer(MissileReloadTimer, this, &AGunBase::OnMissileReloaded, MissileReloadTime, false);
	return true;
}

void AGunBase::LaunchNextMissile()
{
	if (PendingMissileOffsets.Num() == 0)
	{
		GetWorldTimerManager().ClearTimer(MissileLaunchTimer);
		return;
	}
	const FRotator Offset = PendingMissileOffsets[0];
	PendingMissileOffsets.RemoveAt(0);
	// 飛んでいないミサイルを使う
	AMissile* Missile = nullptr;
	for (AMissile* Candidate : MissilePool)
	{
		if (Candidate && !Candidate->IsFlying())
		{
			Missile = Candidate;
			break;
		}
	}
	if (Missile)
	{
		// 今の銃の向きに、決めておいたずれを足す(撃っている間に銃を振ると、その向きへ流れる)
		const FQuat Aim = Muzzle->GetComponentQuat() * Offset.Quaternion();
		const FVector Direction = Aim.GetForwardVector();
		const FVector Start = MissilePod->GetComponentLocation() + Muzzle->GetForwardVector() * 8.f;
		Missile->Launch(Start, Direction, MissileDamage, MissileRadius, this);
	}
	if (PendingMissileOffsets.Num() == 0)
	{
		GetWorldTimerManager().ClearTimer(MissileLaunchTimer);
	}
}

void AGunBase::OnMissileReloaded()
{
	bMissileReady = true;
	UpdateMissileLamp();
	// 撃てるようになったことを軽い振動で知らせる
	if (IsHeld())
	{
		PlayHaptic(GetData()->DryFireHapticAmplitude, GetData()->FireHapticDuration);
	}
}

void AGunBase::UpdateMissileLamp()
{
	if (MissileLampMid)
	{
		MissileLampMid->SetVectorParameterValue(TEXT("Color"), bMissileReady ? MissileReadyColor : MissileReloadingColor);
	}
	// 撃ったら台のミサイルを消し、再装填で戻す
	for (int32 i = 0; i < RackMissileBodies.Num(); ++i)
	{
		RackMissileBodies[i]->SetVisibility(bMissileReady);
		RackMissileNoses[i]->SetVisibility(bMissileReady);
	}
	for (UStaticMeshComponent* Fin : RackMissileFins)
	{
		Fin->SetVisibility(bMissileReady);
	}
}
