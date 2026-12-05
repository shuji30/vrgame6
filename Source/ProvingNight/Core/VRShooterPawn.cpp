#include "Core/VRShooterPawn.h"
#include "Core/ShooterGameState.h"
#include "Core/ShooterGameMode.h"
#include "Core/SettingsSubsystem.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Weapons/GunBase.h"
#include "Weapons/Magazine.h"
#include "Enemies/EnemyBase.h"
#include "UI/RetryTarget.h"
#include "UI/MenuBoard.h"
#include "UI/LevelTravelTarget.h"
#include "Stage/ScrollingScenery.h"
#include "Enemies/CarEnemy.h"
#include "Enemies/BossDrone.h"
#include "Misc/CommandLine.h"
#include "ProvingNight.h"
#include "Camera/CameraComponent.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Components/TextRenderComponent.h"
#include "UI/TextStyle.h"
#include "MotionControllerComponent.h"
#include "HeadMountedDisplayFunctionLibrary.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

AVRShooterPawn::AVRShooterPawn()
{
	PrimaryActorTick.bCanEverTick = false;
	AutoPossessPlayer = EAutoReceiveInput::Player0;

	VROrigin = CreateDefaultSubobject<USceneComponent>(TEXT("VROrigin"));
	SetRootComponent(VROrigin);

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(VROrigin);
	Camera->bLockToHmd = true;

	HeadCollision = CreateDefaultSubobject<USphereComponent>(TEXT("HeadCollision"));
	HeadCollision->SetupAttachment(Camera);
	HeadCollision->InitSphereRadius(15.f);
	// 敵弾(WorldDynamic)とだけ重なる。銃の射線は通す
	HeadCollision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	HeadCollision->SetCollisionObjectType(ECC_Pawn);
	HeadCollision->SetCollisionResponseToAllChannels(ECR_Ignore);
	HeadCollision->SetCollisionResponseToChannel(ECC_WorldDynamic, ECR_Overlap);
	HeadCollision->SetGenerateOverlapEvents(true);

	// Grip ポーズ(握った手の位置と向き)。XR テンプレートと同じく、手のモデルと掴んだ銃をここに付ける
	LeftController = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("LeftController"));
	LeftController->SetupAttachment(VROrigin);
	LeftController->SetTrackingMotionSource(TEXT("LeftGrip"));

	RightController = CreateDefaultSubobject<UMotionControllerComponent>(TEXT("RightController"));
	RightController->SetupAttachment(VROrigin);
	RightController->SetTrackingMotionSource(TEXT("RightGrip"));

	DesktopLeftHand = CreateDefaultSubobject<USceneComponent>(TEXT("DesktopLeftHand"));
	DesktopLeftHand->SetupAttachment(Camera);
	DesktopRightHand = CreateDefaultSubobject<USceneComponent>(TEXT("DesktopRightHand"));
	DesktopRightHand->SetupAttachment(Camera);

	// 手のモデル: XR テンプレートの手。位置合わせはテンプレートの BP_XRPawn と同じ値
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> LeftHandFinder(TEXT("/Game/XRMannequins/Meshes/SKM_MannyXR_left.SKM_MannyXR_left"));
	static ConstructorHelpers::FObjectFinder<USkeletalMesh> RightHandFinder(TEXT("/Game/XRMannequins/Meshes/SKM_MannyXR_right.SKM_MannyXR_right"));
	auto MakeHand = [this](const TCHAR* Name, USceneComponent* Parent, USkeletalMesh* Mesh)
	{
		USkeletalMeshComponent* Hand = CreateDefaultSubobject<USkeletalMeshComponent>(Name);
		Hand->SetupAttachment(Parent);
		Hand->SetSkeletalMesh(Mesh);
		Hand->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Hand->SetGenerateOverlapEvents(false);
		Hand->CastShadow = false;
		return Hand;
	};
	LeftHandMesh = MakeHand(TEXT("LeftHandMesh"), LeftController, LeftHandFinder.Object);
	RightHandMesh = MakeHand(TEXT("RightHandMesh"), RightController, RightHandFinder.Object);
	LeftHandMesh->SetRelativeLocationAndRotation(FVector(-2.98f, -3.5f, 4.56f), FRotator(-25.f, -180.f, 90.f));
	RightHandMesh->SetRelativeLocationAndRotation(FVector(-2.98f, 3.5f, 4.56f), FRotator(25.f, 0.f, 90.f));

	HealthText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("HealthText"));
	HealthText->SetupAttachment(LeftController);
	HealthText->SetRelativeLocationAndRotation(FVector(-10.f, 0.f, 6.f), FRotator(60.f, 180.f, 0.f));
	HealthText->SetWorldSize(3.f);
	HealthText->SetHorizontalAlignment(EHTA_Center);
	HealthText->SetTextRenderColor(FColor(80, 255, 120));
	HealthText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TextStyle::ApplyUnlit(HealthText);

	PauseText = CreateDefaultSubobject<UTextRenderComponent>(TEXT("PauseText"));
	PauseText->SetupAttachment(Camera);
	PauseText->SetRelativeLocationAndRotation(FVector(120.f, 0.f, 0.f), FRotator(0.f, 180.f, 0.f));
	PauseText->SetWorldSize(10.f);
	PauseText->SetHorizontalAlignment(EHTA_Center);
	PauseText->SetVerticalAlignment(EVRTA_TextCenter);
	PauseText->SetText(FText::FromString(TEXT("PAUSED")));
	PauseText->SetTextRenderColor(FColor(0, 220, 255));
	PauseText->SetVisibility(false);
	PauseText->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TextStyle::ApplyUnlit(PauseText);

	// 設計書 3章の割り当て。画面で試すためのキーも並べる
	LeftGripKeys = { EKeys::Vive_Left_Grip_Click };
	RightGripKeys = { EKeys::Vive_Right_Grip_Click, EKeys::G, EKeys::RightMouseButton };
	LeftTriggerKeys = { EKeys::Vive_Left_Trigger_Click, EKeys::F };
	RightTriggerKeys = { EKeys::Vive_Right_Trigger_Click, EKeys::LeftMouseButton, EKeys::SpaceBar };
	LeftTrackpadKeys = { EKeys::Vive_Left_Trackpad_Click };
	RightTrackpadKeys = { EKeys::Vive_Right_Trackpad_Click, EKeys::E };
	MenuKeys = { EKeys::P };
	LeftMenuKeys = { EKeys::Vive_Left_Menu_Click };
	RightMenuKeys = { EKeys::Vive_Right_Menu_Click };
	DesktopMissileKeys = { EKeys::M };
	DesktopReloadKeys = { EKeys::R };
}

void AVRShooterPawn::BeginPlay()
{
	Super::BeginPlay();

	bDesktopMode = !UHeadMountedDisplayFunctionLibrary::IsHeadMountedDisplayEnabled();
	if (bDesktopMode)
	{
		// HMD がないとき: 目の高さにカメラを置き、マウスで向きを変える
		Camera->SetRelativeLocation(FVector(0.f, 0.f, DesktopEyeHeight));
		Camera->bUsePawnControlRotation = true;
		DesktopRightHand->SetRelativeLocation(DesktopRightHandOffset);
		DesktopLeftHand->SetRelativeLocation(DesktopLeftHandOffset);
		LeftHandMesh->SetVisibility(false);
		RightHandMesh->SetVisibility(false);
		HealthText->AttachToComponent(DesktopLeftHand, FAttachmentTransformRules::KeepRelativeTransform);
		HealthText->SetRelativeLocationAndRotation(FVector(10.f, -10.f, 8.f), FRotator(20.f, 160.f, 0.f));
		UE_LOG(LogProvingNight, Log, TEXT("HMD not found: desktop mode"));
	}
	else
	{
		// 立って遊ぶ前提で、床を高さ0にする
		UHeadMountedDisplayFunctionLibrary::SetTrackingOrigin(EHMDTrackingOrigin::LocalFloor);
	}

	// 被弾で視界の縁を赤くするマテリアル(ポストプロセス)。強さ0で置いておき、被弾したときだけ上げる
	if (DamageVignetteMaterial)
	{
		DamageVignetteMid = UMaterialInstanceDynamic::Create(DamageVignetteMaterial, this);
		DamageVignetteMid->SetScalarParameterValue(TEXT("Intensity"), 0.f);
		Camera->PostProcessSettings.AddBlendable(DamageVignetteMid, 1.f);
	}

	BaseActorLocation = GetActorLocation();
	if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
	{
		SettingsHandle = Settings->OnSettingsChanged.AddUObject(this, &AVRShooterPawn::ApplySettings);
	}
	ApplySettings();
	ResetHealth();

#if !UE_BUILD_SHIPPING
	if (bDesktopMode && FParse::Param(FCommandLine::Get(), TEXT("PNAutoTest")))
	{
		UE_LOG(LogProvingNight, Log, TEXT("AutoTest: enabled"));
		GetWorldTimerManager().SetTimer(AutoTestTimer, this, &AVRShooterPawn::AutoTestStep, AutoTestInterval, true, 2.f);
		// -PNAutoTestShotEvery=秒: 一定の間隔で画面を撮る(流れる景色の確認用)
		float ShotEvery = 0.f;
		if (FParse::Value(FCommandLine::Get(), TEXT("PNAutoTestShotEvery="), ShotEvery) && ShotEvery > 0.f)
		{
			GetWorldTimerManager().SetTimer(AutoTestShotTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (APlayerController* PC = Cast<APlayerController>(GetController()))
				{
					PC->ConsoleCommand(TEXT("HighResShot 1"));
				}
			}), ShotEvery, true);
		}
	}
#endif
}

#if !UE_BUILD_SHIPPING
void AVRShooterPawn::AutoTestStep()
{
	// 利き手、続けて反対の手で銃を掴む(二丁拳銃)
	if (!GunIn(bLeftHanded))
	{
		HandleGrip(bLeftHanded);
		UE_LOG(LogProvingNight, Log, TEXT("AutoTest: grab %s"), GunIn(bLeftHanded) ? TEXT("ok") : TEXT("failed"));
		return;
	}
	if (!GunIn(!bLeftHanded) && !FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestOneGun")))
	{
		if (!bAutoTestTriedSecond)
		{
			bAutoTestTriedSecond = true;
			HandleGrip(!bLeftHanded);
			UE_LOG(LogProvingNight, Log, TEXT("AutoTest: grab second %s"), GunIn(!bLeftHanded) ? TEXT("ok") : TEXT("none"));
			return;
		}
	}
	// 追跡戦なら、乗っている車の速さを1秒ごとに記録する(速さの確認用)
	{
		static int32 SpeedLogStep = 0;
		if (++SpeedLogStep % 3 == 0)
		{
			for (TActorIterator<AScrollingScenery> It(GetWorld()); It; ++It)
			{
				UE_LOG(LogProvingNight, Log, TEXT("AutoTest: van %.0f km/h"), It->GetSpeedKmh());
			}
		}
	}
	// 台に特殊武器が出ていたら、利き手の拳銃と持ち替える(武器箱の確認用)
	if (AGunBase* Held = GunIn(bLeftHanded); Held && !Held->IsSpecialWeapon())
	{
		for (TActorIterator<AGunBase> It(GetWorld()); It; ++It)
		{
			if (It->IsSpecialWeapon() && !It->IsHeld())
			{
				Held->Release();
				SwappedGunIn(bLeftHanded) = Held;
				GrabInto(bLeftHanded, *It);
				UE_LOG(LogProvingNight, Log, TEXT("AutoTest: swap to %s"), *It->GetClass()->GetName());
				return;
			}
		}
	}
	// 撃つ銃: 2丁あれば交互に
	static bool bUseOffHand = false;
	bUseOffHand = !bUseOffHand && GunIn(!bLeftHanded) != nullptr;
	AGunBase* HeldGun = GunIn(bUseOffHand ? !bLeftHanded : bLeftHanded);

	// -PNAutoTestPassive: 撃たずに見ているだけ(被弾と GAME OVER の確認)。途中で画面を撮る
	if (FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestPassive")))
	{
		static int32 Steps = 0;
		++Steps;
		if (Steps == 25 || Steps == 45)
		{
			if (APlayerController* PC = Cast<APlayerController>(GetController()))
			{
				PC->ConsoleCommand(TEXT("HighResShot 1"));
			}
		}
		UE_LOG(LogProvingNight, Log, TEXT("AutoTest: health %.0f"), Health);
		return;
	}

	// -PNAutoTestMenu: タイトルで設定の板のボタンを撃ってから(効果音を下げ、BGM を上げ、リロードを簡易に)、START を撃つ
	if (FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestMenu")))
	{
		static int32 MenuStep = 0;
		const int32 Sequence[] = { 6, -1, 9, -1, 5, -1 };
		AMenuBoard* Board = nullptr;
		for (TActorIterator<AMenuBoard> It(GetWorld()); It; ++It)
		{
			Board = It->IsHidden() ? nullptr : *It;
			break;
		}
		if (Board && MenuStep < UE_ARRAY_COUNT(Sequence))
		{
			const int32 Button = Sequence[MenuStep++];
			if (Button < 0)
			{
				if (APlayerController* PC = Cast<APlayerController>(GetController()))
				{
					PC->ConsoleCommand(TEXT("HighResShot 1"));
				}
				return;
			}
			const FVector Aim = Board->GetButtonLocation(Button);
			if (AController* C = GetController())
			{
				C->SetControlRotation((Aim - Camera->GetComponentLocation()).Rotation());
			}
			// 小さいボタンなので、銃口から狙いが通るように向きを2回合わせる(銃口は握りより上にある)
			for (int32 i = 0; i < 2; ++i)
			{
				const FTransform MuzzleXf = HeldGun->GetMuzzleTransform();
				const FQuat Fix = FQuat::FindBetweenNormals(MuzzleXf.GetUnitAxis(EAxis::X), (Aim - MuzzleXf.GetLocation()).GetSafeNormal());
				HeldGun->SetActorRotation(Fix * HeldGun->GetActorQuat());
			}
			HeldGun->Fire();
			UE_LOG(LogProvingNight, Log, TEXT("AutoTest: menu button %d"), Button);
			return;
		}
	}

	// 狙う相手: 出ている敵の中で一番近いもの。なければ再挑戦の標的
	AActor* Target = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (TActorIterator<AEnemyBase> It(GetWorld()); It; ++It)
	{
		if (It->IsActive() && !It->IsFriendly())
		{
			const float Dist = FVector::Dist(It->GetActorLocation(), GetActorLocation());
			if (Dist < BestDist)
			{
				BestDist = Dist;
				Target = *It;
			}
		}
	}
	// -PNAutoTestTravel: 敵がいないときは、出ているマップ移動の的を撃つ
	if (!Target && FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestTravel")))
	{
		for (TActorIterator<ALevelTravelTarget> It(GetWorld()); It; ++It)
		{
			if (!It->IsHidden())
			{
				Target = *It;
			}
		}
	}
	if (!Target)
	{
		// 最初に置いた的(START / RETRY)を撃つ
		for (TActorIterator<ARetryTarget> It(GetWorld()); It; ++It)
		{
			if (!It->IsHidden())
			{
				Target = *It;
				break;
			}
		}
	}
	if (!Target)
	{
		// チュートリアルのリロードの手順: 的がないときは撃ち切ってからリロードする(青い標的が出ているときは撃たない)
		const AShooterGameMode* GM = GetWorld()->GetAuthGameMode<AShooterGameMode>();
		bool bFriendlyOut = false;
		for (TActorIterator<AEnemyBase> It(GetWorld()); It; ++It)
		{
			bFriendlyOut |= It->IsActive() && It->IsFriendly();
		}
		UE_LOG(LogProvingNight, Log, TEXT("AutoTest: no target (phase %d, friendly %d, ammo %d)"), GM ? static_cast<int32>(GM->GetPhase()) : -1, bFriendlyOut ? 1 : 0, HeldGun->GetAmmo());
		if (GM && GM->GetPhase() == EShooterPhase::Tutorial && !bFriendlyOut)
		{
			if (HeldGun->GetAmmo() > 0)
			{
				HeldGun->Fire();
			}
			else
			{
				ReloadGun(HeldGun);
				UE_LOG(LogProvingNight, Log, TEXT("AutoTest: tutorial reload"));
			}
		}
		return;
	}

	if (HeldGun->GetAmmo() <= 0)
	{
		ReloadGun(HeldGun);
		UE_LOG(LogProvingNight, Log, TEXT("AutoTest: reload"));
		return;
	}

	// 目と銃を相手に向けて撃つ
	// 当たり判定のある部品の中心を狙う(追跡車は原点が路面にある)
	const FBox Bounds = Target->GetComponentsBoundingBox(false);
	FVector Aim = Bounds.IsValid ? Bounds.GetCenter() : Target->GetActorLocation();
	// ボスは今の段階の弱点を狙う
	if (const ABossDrone* Boss = Cast<ABossDrone>(Target))
	{
		Aim = Boss->GetWeakpointLocation();
	}
	// -PNAutoTestTire: 追跡車はタイヤを狙う(横転の確認用)
	if (const ACarEnemy* Car = Cast<ACarEnemy>(Target); Car && FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestTire")))
	{
		Aim = Car->GetTireAimLocation();
	}
	if (AController* C = GetController())
	{
		C->SetControlRotation((Aim - Camera->GetComponentLocation()).Rotation());
	}
	HeldGun->SetActorRotation((Aim - HeldGun->GetActorLocation()).Rotation());
	// -PNAutoTestMissile: 撃てるときはミサイルを撃つ(ミサイルの確認用)
	if (FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestMissile")) && HeldGun->IsMissileReady() && HeldGun->FireMissiles())
	{
		UE_LOG(LogProvingNight, Log, TEXT("AutoTest: missiles"));
	}
	HeldGun->Fire();

	// -PNAutoTestShot: 撃った直後の画面を撮る(弾の軌跡と銃の見た目の確認)
	if (FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestShot")))
	{
		// 撮る回は -PNAutoTestShotAt=4,9,60 のように指定できる(既定は 4 と 9)
		static int32 Shots = 0;
		++Shots;
		FString ShotAt = TEXT("4,9");
		FParse::Value(FCommandLine::Get(), TEXT("PNAutoTestShotAt="), ShotAt);
		TArray<FString> ShotList;
		ShotAt.ParseIntoArray(ShotList, TEXT(","));
		if (ShotList.Contains(FString::FromInt(Shots)))
		{
			// 撃破の演出が広がるのを待ってから撮る
			FTimerHandle ShotTimer;
			GetWorldTimerManager().SetTimer(ShotTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
			{
				if (APlayerController* PC = Cast<APlayerController>(GetController()))
				{
					PC->ConsoleCommand(TEXT("HighResShot 1"));
				}
			}), 0.1f, false);
		}
	}
}
#endif

UInputAction* AVRShooterPawn::MakeAction(const TCHAR* Name, const TArray<FKey>& Keys, bool bAxis2D)
{
	UInputAction* Action = NewObject<UInputAction>(this, Name);
	Action->ValueType = bAxis2D ? EInputActionValueType::Axis2D : EInputActionValueType::Boolean;
	for (const FKey& Key : Keys)
	{
		MappingContext->MapKey(Action, Key);
	}
	CreatedActions.Add(Action);
	return Action;
}

void AVRShooterPawn::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	UEnhancedInputComponent* Input = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!Input)
	{
		UE_LOG(LogProvingNight, Error, TEXT("Enhanced Input is not the default input component"));
		return;
	}

	UInputAction* GripL = GripLeftAction;
	UInputAction* GripR = GripRightAction;
	UInputAction* TriggerL = TriggerLeftAction;
	UInputAction* TriggerR = TriggerRightAction;
	UInputAction* PadL = TrackpadLeftAction;
	UInputAction* PadR = TrackpadRightAction;
	UInputAction* Menu = MenuAction;
	UInputAction* MenuL = MenuLeftAction;
	UInputAction* MenuR = MenuRightAction;
	UInputAction* Missile = DesktopMissileAction;
	UInputAction* Reload = DesktopReloadAction;
	UInputAction* Look = DesktopLookAction;

	CreatedActions.Reset();
	if (InputMapping && GripL && GripR && TriggerL && TriggerR && PadL && PadR && Menu && MenuL && MenuR && Missile && Reload && Look)
	{
		// VR 用: アセットの割り当てを使う
		MappingContext = InputMapping;
	}
	else
	{
		// アセットがないとき(画面での確認用): Pawn の設定(キーの配列)から作る。VR のコントローラーには届かない
		UE_LOG(LogProvingNight, Warning, TEXT("Input assets are not set on %s. VR controller input will not work."), *GetClass()->GetName());
		MappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_ProvingNight_Runtime"));
		GripL = MakeAction(TEXT("IA_Grip_Left"), LeftGripKeys);
		GripR = MakeAction(TEXT("IA_Grip_Right"), RightGripKeys);
		TriggerL = MakeAction(TEXT("IA_Trigger_Left"), LeftTriggerKeys);
		TriggerR = MakeAction(TEXT("IA_Trigger_Right"), RightTriggerKeys);
		PadL = MakeAction(TEXT("IA_Trackpad_Left"), LeftTrackpadKeys);
		PadR = MakeAction(TEXT("IA_Trackpad_Right"), RightTrackpadKeys);
		Menu = MakeAction(TEXT("IA_Menu"), MenuKeys);
		Menu->bTriggerWhenPaused = true;
		MenuL = MakeAction(TEXT("IA_Menu_Left"), LeftMenuKeys);
		MenuL->bTriggerWhenPaused = true;
		MenuR = MakeAction(TEXT("IA_Menu_Right"), RightMenuKeys);
		MenuR->bTriggerWhenPaused = true;
		Missile = MakeAction(TEXT("IA_DesktopMissile"), DesktopMissileKeys);
		Reload = MakeAction(TEXT("IA_DesktopReload"), DesktopReloadKeys);
		Look = MakeAction(TEXT("IA_DesktopLook"), { EKeys::Mouse2D }, true);
	}

	Input->BindAction(GripL, ETriggerEvent::Started, this, &AVRShooterPawn::OnGripLeft);
	Input->BindAction(GripR, ETriggerEvent::Started, this, &AVRShooterPawn::OnGripRight);
	Input->BindAction(TriggerL, ETriggerEvent::Started, this, &AVRShooterPawn::OnTriggerLeftPressed);
	Input->BindAction(TriggerR, ETriggerEvent::Started, this, &AVRShooterPawn::OnTriggerRightPressed);
	Input->BindAction(TriggerL, ETriggerEvent::Completed, this, &AVRShooterPawn::OnTriggerLeftReleased);
	Input->BindAction(TriggerR, ETriggerEvent::Completed, this, &AVRShooterPawn::OnTriggerRightReleased);
	Input->BindAction(PadL, ETriggerEvent::Started, this, &AVRShooterPawn::OnTrackpadLeft);
	Input->BindAction(PadR, ETriggerEvent::Started, this, &AVRShooterPawn::OnTrackpadRight);
	Input->BindAction(Menu, ETriggerEvent::Started, this, &AVRShooterPawn::OnMenu);
	Input->BindAction(MenuL, ETriggerEvent::Started, this, &AVRShooterPawn::OnMenuLeftPressed);
	Input->BindAction(MenuR, ETriggerEvent::Started, this, &AVRShooterPawn::OnMenuRightPressed);
	Input->BindAction(MenuL, ETriggerEvent::Completed, this, &AVRShooterPawn::OnMenuLeftReleased);
	Input->BindAction(MenuR, ETriggerEvent::Completed, this, &AVRShooterPawn::OnMenuRightReleased);
	Input->BindAction(Missile, ETriggerEvent::Started, this, &AVRShooterPawn::OnDesktopMissile);
	Input->BindAction(Reload, ETriggerEvent::Started, this, &AVRShooterPawn::OnDesktopReload);
	Input->BindAction(Look, ETriggerEvent::Triggered, this, &AVRShooterPawn::OnLook);

	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			// プロジェクト設定で登録済みなら同じものを重ねて足すだけ(優先度の更新)
			Subsystem->AddMappingContext(MappingContext, 0);
		}
	}
}

USceneComponent* AVRShooterPawn::GetHand(bool bDominant) const
{
	const bool bLeft = bDominant ? bLeftHanded : !bLeftHanded;
	if (bDesktopMode)
	{
		return bLeft ? DesktopLeftHand.Get() : DesktopRightHand.Get();
	}
	return bLeft ? static_cast<USceneComponent*>(LeftController.Get()) : static_cast<USceneComponent*>(RightController.Get());
}

EControllerHand AVRShooterPawn::GetControllerHand(bool bDominant) const
{
	const bool bLeft = bDominant ? bLeftHanded : !bLeftHanded;
	return bLeft ? EControllerHand::Left : EControllerHand::Right;
}

// --- 入力の振り分け ---
void AVRShooterPawn::OnGripLeft(const FInputActionValue&) { HandleGrip(true); }
void AVRShooterPawn::OnGripRight(const FInputActionValue&) { HandleGrip(false); }
void AVRShooterPawn::OnTriggerLeftPressed(const FInputActionValue&) { HandleTriggerPressed(true); }
void AVRShooterPawn::OnTriggerRightPressed(const FInputActionValue&) { HandleTriggerPressed(false); }
void AVRShooterPawn::OnTriggerLeftReleased(const FInputActionValue&) { HandleTriggerReleased(true); }
void AVRShooterPawn::OnTriggerRightReleased(const FInputActionValue&) { HandleTriggerReleased(false); }
void AVRShooterPawn::OnTrackpadLeft(const FInputActionValue&) { HandleTrackpad(true); }
void AVRShooterPawn::OnTrackpadRight(const FInputActionValue&) { HandleTrackpad(false); }

void AVRShooterPawn::HandleGrip(bool bLeftHand)
{
	// グリップで、その手の近くの銃を掴む(二丁拳銃、設計書 3章)。一度持った銃は放さない
	if (AGunBase* Held = GunIn(bLeftHand))
	{
		// 台の上の特殊武器の近くなら、持っている拳銃と持ち替える(拳銃は台に戻り、特殊武器を失うと手に戻る)
		if (!Held->IsSpecialWeapon())
		{
			if (AGunBase* Special = FindSpecialWeaponNear(GetSideHand(bLeftHand)))
			{
				if (SupportedGun == Held)
				{
					Held->SetTwoHanded(false);
					SupportedGun = nullptr;
					bSupporting = false;
				}
				Held->Release();
				SwappedGunIn(bLeftHand) = Held;
				GrabInto(bLeftHand, Special);
				return;
			}
		}
		// 弾切れで銃を横に倒しているときだけリロード(かんたんリロード)
		if (Held->GetAmmo() <= 0 && IsGunTiltedSideways(Held) && !Held->IsSpecialWeapon())
		{
			ReloadGun(Held);
		}
		return;
	}
	// 空いた手が両手持ちや予備マガジンに使われていたら、先に終える
	if (SupportedGun || MagazineTargetGun)
	{
		HandleTriggerReleased(bLeftHand);
	}
	USceneComponent* Hand = GetSideHand(bLeftHand);
	if (AGunBase* Gun = FindGrabbableGun(Hand))
	{
		GrabInto(bLeftHand, Gun);
	}
}

void AVRShooterPawn::GrabInto(bool bLeftHand, AGunBase* Gun)
{
	GunIn(bLeftHand) = Gun;
	Gun->SetOwner(this);
	Gun->Grab(GetSideHand(bLeftHand), GetSideControllerHand(bLeftHand), !bDesktopMode);
	Gun->OnDepleted.AddUniqueDynamic(this, &AVRShooterPawn::HandleGunDepleted);
}

AGunBase* AVRShooterPawn::FindSpecialWeaponNear(USceneComponent* Hand) const
{
	const float Range = bDesktopMode ? DesktopGrabRange : GrabRadius;
	AGunBase* Best = nullptr;
	float BestDist = Range;
	for (TActorIterator<AGunBase> It(GetWorld()); It; ++It)
	{
		if (It->IsHeld() || !It->IsSpecialWeapon())
		{
			continue;
		}
		const float Dist = FVector::Dist(It->GetActorLocation(), Hand->GetComponentLocation());
		if (Dist <= BestDist)
		{
			Best = *It;
			BestDist = Dist;
		}
	}
	return Best;
}

void AVRShooterPawn::HandleGunDepleted(AGunBase* Gun)
{
	for (const bool bLeft : { true, false })
	{
		if (GunIn(bLeft) == Gun)
		{
			LoseSpecialWeapon(bLeft);
		}
	}
}

void AVRShooterPawn::LoseSpecialWeapons()
{
	for (const bool bLeft : { true, false })
	{
		if (GunIn(bLeft) && GunIn(bLeft)->IsSpecialWeapon())
		{
			LoseSpecialWeapon(bLeft);
		}
	}
}

void AVRShooterPawn::LoseSpecialWeapon(bool bLeftHand)
{
	AGunBase* Special = GunIn(bLeftHand);
	if (!Special)
	{
		return;
	}
	if (SupportedGun == Special)
	{
		SupportedGun = nullptr;
		bSupporting = false;
	}
	GunIn(bLeftHand) = nullptr;
	Special->Release();
	Special->Destroy();
	// 持ち替える前の拳銃を手に戻す。なければ台の上の空いた拳銃
	AGunBase* Back = SwappedGunIn(bLeftHand);
	SwappedGunIn(bLeftHand) = nullptr;
	if (!Back || Back->IsHeld())
	{
		Back = nullptr;
		for (TActorIterator<AGunBase> It(GetWorld()); It; ++It)
		{
			if (!It->IsHeld() && !It->IsSpecialWeapon())
			{
				Back = *It;
				break;
			}
		}
	}
	if (Back)
	{
		GrabInto(bLeftHand, Back);
	}
	UE_LOG(LogProvingNight, Log, TEXT("Special weapon lost (%s hand)"), bLeftHand ? TEXT("left") : TEXT("right"));
}

void AVRShooterPawn::ReleaseGun()
{
	for (const bool bLeft : { true, false })
	{
		if (AGunBase* Gun = GunIn(bLeft))
		{
			Gun->Release();
			GunIn(bLeft) = nullptr;
		}
	}
	bSupporting = false;
	SupportedGun = nullptr;
}

AGunBase* AVRShooterPawn::FindGrabbableGun(USceneComponent* Hand) const
{
	const float Range = bDesktopMode ? DesktopGrabRange : GrabRadius;
	AGunBase* Best = nullptr;
	float BestDist = Range;
	for (TActorIterator<AGunBase> It(GetWorld()); It; ++It)
	{
		if (It->IsHeld())
		{
			continue;
		}
		const float Dist = FVector::Dist(It->GetActorLocation(), Hand->GetComponentLocation());
		if (Dist <= BestDist)
		{
			Best = *It;
			BestDist = Dist;
		}
	}
	return Best;
}

void AVRShooterPawn::HandleTriggerPressed(bool bLeftHand)
{
	// 銃を持っている手なら、その銃を撃つ(連射の銃は引いている間撃ち続ける)
	if (AGunBase* Gun = GunIn(bLeftHand))
	{
		Gun->StartTrigger();
		return;
	}

	// 空いた手: もう一方の手の銃に添えれば両手持ち、腰に下ろしていれば予備マガジンを掴む
	AGunBase* OtherGun = GunIn(!bLeftHand);
	if (!OtherGun)
	{
		return;
	}
	USceneComponent* FreeHand = GetSideHand(bLeftHand);
	if (FVector::Dist(FreeHand->GetComponentLocation(), OtherGun->GetSupportGripLocation()) <= SupportGripRadius)
	{
		bSupporting = true;
		SupportedGun = OtherGun;
		OtherGun->SetTwoHanded(true);
		return;
	}
	if (!HeldMagazine && !OtherGun->IsSpecialWeapon() && (bDesktopMode || IsHandAtHip(FreeHand)))
	{
		FActorSpawnParameters Params;
		Params.Owner = this;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		HeldMagazine = GetWorld()->SpawnActor<AMagazine>(OtherGun->GetMagazineClass(), FreeHand->GetComponentTransform(), Params);
		if (HeldMagazine)
		{
			MagazineTargetGun = OtherGun;
			HeldMagazine->Refill(OtherGun->GetMagazineSize());
			HeldMagazine->AttachToHand(FreeHand);
			GetWorldTimerManager().SetTimer(MagazineTimer, this, &AVRShooterPawn::CheckMagazineInsert, MagazineCheckInterval, true);
		}
	}
}

void AVRShooterPawn::HandleTriggerReleased(bool bLeftHand)
{
	// 銃を持っている手は両手持ちも予備マガジンもしない
	if (AGunBase* Gun = GunIn(bLeftHand))
	{
		Gun->StopTrigger();
		return;
	}
	if (bSupporting)
	{
		bSupporting = false;
		if (SupportedGun)
		{
			SupportedGun->SetTwoHanded(false);
		}
		SupportedGun = nullptr;
	}
	// トリガーを引いている間だけマガジンを持つ
	if (HeldMagazine)
	{
		HeldMagazine->Drop();
		HeldMagazine = nullptr;
		GetWorldTimerManager().ClearTimer(MagazineTimer);
	}
	MagazineTargetGun = nullptr;
}

void AVRShooterPawn::HandleTrackpad(bool bLeftHand)
{
	// その手の銃のマガジンを抜く(特殊武器は予備マガジンがないので抜かない)
	if (AGunBase* Gun = GunIn(bLeftHand); Gun && !Gun->IsSpecialWeapon())
	{
		Gun->EjectMagazine();
	}
}

bool AVRShooterPawn::IsHandAtHip(USceneComponent* Hand) const
{
	const FVector Head = Camera->GetComponentLocation();
	const FVector HandLoc = Hand->GetComponentLocation();
	return (Head.Z - HandLoc.Z) >= HipDropFromHead && FVector::Dist2D(Head, HandLoc) <= HipHorizontalRadius;
}

void AVRShooterPawn::CheckMagazineInsert()
{
	AGunBase* Gun = MagazineTargetGun;
	if (!HeldMagazine || !Gun)
	{
		GetWorldTimerManager().ClearTimer(MagazineTimer);
		return;
	}
	if (Gun->HasMagazine())
	{
		return;
	}
	if (FVector::Dist(HeldMagazine->GetActorLocation(), Gun->GetMagWellLocation()) <= MagazineInsertRadius)
	{
		if (Gun->InsertMagazine(HeldMagazine))
		{
			HeldMagazine = nullptr;
			MagazineTargetGun = nullptr;
			GetWorldTimerManager().ClearTimer(MagazineTimer);
		}
	}
}

void AVRShooterPawn::OnDesktopReload(const FInputActionValue&)
{
	// 画面で試すとき用: 排出して新しいマガジンを入れる
	ReloadHeldGun();
}

bool AVRShooterPawn::IsGunTiltedSideways(const AGunBase* Gun) const
{
	if (!Gun)
	{
		return false;
	}
	// 銃の上方向とワールドの上方向のなす角で判定する(左右どちらに倒してもよい)
	const float CosAngle = FVector::DotProduct(Gun->GetActorUpVector(), FVector::UpVector);
	return CosAngle <= FMath::Cos(FMath::DegreesToRadians(TiltReloadAngleDegrees));
}

void AVRShooterPawn::ReloadHeldGun()
{
	ReloadGun(LeftGun);
	ReloadGun(RightGun);
}

void AVRShooterPawn::ReloadGun(AGunBase* Gun)
{
	if (!Gun || Gun->IsSpecialWeapon())
	{
		return;
	}
	Gun->EjectMagazine();
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	if (AMagazine* Mag = GetWorld()->SpawnActor<AMagazine>(Gun->GetMagazineClass(), Gun->GetActorTransform(), Params))
	{
		Mag->Refill(Gun->GetMagazineSize());
		Gun->InsertMagazine(Mag);
	}
}

void AVRShooterPawn::OnMenu(const FInputActionValue&)
{
	// 画面で試すときのポーズ切り替え
	SetPaused(!UGameplayStatics::IsGamePaused(this));
}

void AVRShooterPawn::SetPaused(bool bPause)
{
	if (!Cast<APlayerController>(GetController()))
	{
		return;
	}
	UGameplayStatics::SetGamePaused(this, bPause);
	PauseText->SetVisibility(bPause);
}

void AVRShooterPawn::HandleMenuPressed(bool bLeftHand)
{
	const int32 Index = bLeftHand ? 0 : 1;
	if (UGameplayStatics::IsGamePaused(this))
	{
		// ポーズ中は押すだけで再開する
		SetPaused(false);
		bMenuPressConsumed[Index] = true;
		return;
	}
	bMenuPressConsumed[Index] = false;
	GetWorldTimerManager().SetTimer(MenuHoldTimer[Index], FTimerDelegate::CreateWeakLambda(this, [this, Index]()
	{
		// 押し続けたのでポーズ。離してもミサイルは撃たない
		bMenuPressConsumed[Index] = true;
		SetPaused(true);
	}), MenuHoldTime, false);
}

void AVRShooterPawn::HandleMenuReleased(bool bLeftHand)
{
	const int32 Index = bLeftHand ? 0 : 1;
	GetWorldTimerManager().ClearTimer(MenuHoldTimer[Index]);
	if (bMenuPressConsumed[Index])
	{
		bMenuPressConsumed[Index] = false;
		return;
	}
	// 短く押した: その手の銃からミサイル
	if (AGunBase* Gun = GunIn(bLeftHand))
	{
		Gun->FireMissiles();
	}
}

void AVRShooterPawn::OnDesktopMissile(const FInputActionValue&)
{
	for (const bool bLeft : { false, true })
	{
		if (AGunBase* Gun = GunIn(bLeft))
		{
			Gun->FireMissiles();
		}
	}
}

void AVRShooterPawn::OnLook(const FInputActionValue& Value)
{
	if (!bDesktopMode)
	{
		return;
	}
	const FVector2D Axis = Value.Get<FVector2D>();
	AddControllerYawInput(Axis.X * DesktopLookSensitivity);
	AddControllerPitchInput(-Axis.Y * DesktopLookSensitivity);
}

// --- 体力 ---
void AVRShooterPawn::ResetHealth()
{
	Health = MaxHealth;
	UpdateHealthText();
}

void AVRShooterPawn::Heal(float Amount)
{
	Health = FMath::Min(MaxHealth, Health + Amount);
	UpdateHealthText();
}

void AVRShooterPawn::ApplyPlayerDamage(float Damage)
{
	if (!bCanTakeDamage || Health <= 0.f)
	{
		return;
	}
#if !UE_BUILD_SHIPPING
	// 確認用: -PNAutoTestGod なら被弾しても減らない(最後のシーンまで自動で通すため)
	if (FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestGod")))
	{
		return;
	}
#endif
	Health = FMath::Max(0.f, Health - Damage);
	UpdateHealthText();
	// 被弾すると特殊武器を失って拳銃に戻る(設計書 4章)
	LoseSpecialWeapons();

	if (AShooterGameState* GS = GetWorld()->GetGameState<AShooterGameState>())
	{
		GS->ResetCombo();
	}

	// 被弾表現は視界の縁だけ(設計書 3章)。カメラは動かさない
	DamageTime = GetWorld()->GetTimeSeconds();
	UpdateDamageVignette();
	GetWorldTimerManager().SetTimer(VignetteTimer, this, &AVRShooterPawn::UpdateDamageVignette, DamageVignetteUpdateInterval, true);

	APlayerController* HapticPC = AreHapticsEnabled() ? Cast<APlayerController>(GetController()) : nullptr;
	if (APlayerController* PC = HapticPC)
	{
		PC->SetHapticsByValue(1.f, DamageHapticAmplitude, EControllerHand::Left);
		PC->SetHapticsByValue(1.f, DamageHapticAmplitude, EControllerHand::Right);
		GetWorldTimerManager().SetTimer(HapticTimer, this, &AVRShooterPawn::StopHaptics, DamageHapticDuration, false);
	}

	if (Health <= 0.f)
	{
		bCanTakeDamage = false;
		OnPlayerDefeated.Broadcast();
	}
}

void AVRShooterPawn::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
	{
		Settings->OnSettingsChanged.Remove(SettingsHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AVRShooterPawn::ApplySettings()
{
	const USettingsSubsystem* Settings = USettingsSubsystem::Get(this);
	if (!Settings)
	{
		return;
	}
	const FPlayerSettings& S = Settings->GetSettings();
	bLeftHanded = S.bLeftHanded;
	if (!bDesktopMode)
	{
		// 体力表示は利き手でない側の手首
		HealthText->AttachToComponent(bLeftHanded ? RightController : LeftController, FAttachmentTransformRules::KeepRelativeTransform);
		// 座位: 床の高さを下げて、立ったときと同じ目の高さで撃てるようにする(設定を変えた瞬間に1回だけ動く)
		SetActorLocation(BaseActorLocation + FVector(0.f, 0.f, S.bSeated ? SeatedHeightOffset : 0.f));
	}
	if (S.bSimpleReload)
	{
		GetWorldTimerManager().SetTimer(SimpleReloadTimer, this, &AVRShooterPawn::CheckSimpleReload, SimpleReloadCheckInterval, true);
	}
	else
	{
		GetWorldTimerManager().ClearTimer(SimpleReloadTimer);
	}
	UE_LOG(LogProvingNight, Log, TEXT("Settings applied: %s-handed, %s, reload %s, fx %d, music %d, haptics %s"),
		S.bLeftHanded ? TEXT("left") : TEXT("right"), S.bSeated ? TEXT("seated") : TEXT("standing"), S.bSimpleReload ? TEXT("simple") : TEXT("manual"),
		S.EffectsVolume, S.MusicVolume, S.bHaptics ? TEXT("on") : TEXT("off"));
}

void AVRShooterPawn::CheckSimpleReload()
{
	// 弾の減った拳銃を持った手を腰に下げたら、空のマガジンを落として満タンを入れる(特殊武器は除く)
	for (const bool bLeft : { true, false })
	{
		AGunBase* Gun = GunIn(bLeft);
		if (Gun && !Gun->IsSpecialWeapon() && Gun->GetAmmo() < Gun->GetMagazineSize() && IsHandAtHip(GetSideHand(bLeft)))
		{
			ReloadGun(Gun);
		}
	}
}

bool AVRShooterPawn::AreHapticsEnabled() const
{
	const USettingsSubsystem* Settings = USettingsSubsystem::Get(this);
	return !Settings || Settings->GetSettings().bHaptics;
}

void AVRShooterPawn::StopHaptics()
{
	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		PC->SetHapticsByValue(0.f, 0.f, EControllerHand::Left);
		PC->SetHapticsByValue(0.f, 0.f, EControllerHand::Right);
	}
}

void AVRShooterPawn::UpdateDamageVignette()
{
	const float Alpha = FMath::Clamp(static_cast<float>((GetWorld()->GetTimeSeconds() - DamageTime) / DamageVignetteTime), 0.f, 1.f);
	if (DamageVignetteMid)
	{
		// 視界の縁だけを赤くし、時間とともに薄くする(点滅させない)
		DamageVignetteMid->SetScalarParameterValue(TEXT("Intensity"), 1.f - Alpha);
	}
	else
	{
		Camera->PostProcessSettings.bOverride_VignetteIntensity = true;
		Camera->PostProcessSettings.VignetteIntensity = FMath::Lerp(DamageVignetteIntensity, 0.f, Alpha);
	}
	if (Alpha >= 1.f)
	{
		GetWorldTimerManager().ClearTimer(VignetteTimer);
	}
}

void AVRShooterPawn::UpdateHealthText()
{
	const int32 Shown = FMath::CeilToInt(Health);
	HealthText->SetText(FText::FromString(FString::Printf(TEXT("HP %d"), Shown)));
	const float Ratio = MaxHealth > 0.f ? Health / MaxHealth : 0.f;
	HealthText->SetTextRenderColor(Ratio > 0.5f ? FColor(80, 255, 120) : (Ratio > 0.25f ? FColor(255, 220, 60) : FColor(255, 70, 50)));
}
