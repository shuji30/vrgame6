#include "Core/ShooterGameMode.h"
#include "Core/ShooterGameState.h"
#include "Core/VRShooterPawn.h"
#include "Data/StageDataAsset.h"
#include "Enemies/EnemySpawner.h"
#include "UI/ScoreBoard.h"
#include "UI/RetryTarget.h"
#include "UI/MenuBoard.h"
#include "Core/SettingsSubsystem.h"
#include "Core/TutorialDirector.h"
#include "GeneralProjectSettings.h"
#include "Kismet/KismetMaterialLibrary.h"
#include "Materials/MaterialParameterCollection.h"
#include "Sound/SoundClass.h"
#include "Sound/SoundMix.h"
#include "Engine/PointLight.h"
#include "Components/PointLightComponent.h"
#include "Weapons/GunStand.h"
#include "Weapons/GunBase.h"
#include "ProvingNight.h"
#include "Camera/PlayerCameraManager.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerStart.h"
#include "TimerManager.h"
#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"

#define LOCTEXT_NAMESPACE "ShooterGameMode"

AShooterGameMode::AShooterGameMode()
{
	DefaultPawnClass = AVRShooterPawn::StaticClass();
	GameStateClass = AShooterGameState::StaticClass();
	SpawnerClass = AEnemySpawner::StaticClass();
	ScoreBoardClass = AScoreBoard::StaticClass();
	GunStandClass = AGunStand::StaticClass();
	RetryTargetClass = ARetryTarget::StaticClass();
	MenuBoardClass = AMenuBoard::StaticClass();
}

void AShooterGameMode::StartPlay()
{
	Super::StartPlay();
	SetupActors();
	StartMusic();
	if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
	{
		SettingsHandle = Settings->OnSettingsChanged.AddUObject(this, &AShooterGameMode::ApplyAudioSettings);
	}
	ApplyAudioSettings();
	ShowTitle();
}

void AShooterGameMode::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
	{
		Settings->OnSettingsChanged.Remove(SettingsHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AShooterGameMode::ApplyAudioSettings()
{
	const USettingsSubsystem* Settings = USettingsSubsystem::Get(this);
	const float Music01 = Settings ? Settings->GetSettings().MusicVolume / 100.f : MusicVolume;
	const float Effects01 = Settings ? Settings->GetSettings().EffectsVolume / 100.f : 1.f;
	if (MusicComponent)
	{
		MusicComponent->SetVolumeMultiplier(Music01);
	}
	// 効果音は音の分類ごとまとめて変える(BGM はこの分類に入っていない)
	if (EffectsSoundClass && VolumeSoundMix)
	{
		UGameplayStatics::SetSoundMixClassOverride(this, VolumeSoundMix, EffectsSoundClass, Effects01, 1.f, 0.f, true);
		if (!bSoundMixPushed)
		{
			UGameplayStatics::PushSoundMixModifier(this, VolumeSoundMix);
			bSoundMixPushed = true;
		}
	}
}

void AShooterGameMode::ApplySceneTint()
{
	if (!RangeParameters)
	{
		return;
	}
	// タイトルは元の色。シーンごとの色は暗転中(カウントダウンの頭)に替える
	FLinearColor Tint(1.f, 1.f, 1.f, 0.f);
	if (Phase != EShooterPhase::WaitingForStart && Phase != EShooterPhase::Tutorial && StageData && StageData->Scenes.IsValidIndex(SceneIndex))
	{
		Tint = StageData->Scenes[SceneIndex].GlowTint;
	}
	UKismetMaterialLibrary::SetVectorParameterValue(this, RangeParameters, TEXT("SceneTint"), Tint);

	// 壁を照らすネオンの点光源も同じ色合いにする(発光の帯だけでは景色が変わったと分かりにくいため)
	if (!bTintedLightsCollected)
	{
		bTintedLightsCollected = true;
		for (TActorIterator<APointLight> It(GetWorld()); It; ++It)
		{
			if (UPointLightComponent* Light = Cast<UPointLightComponent>(It->GetLightComponent()))
			{
				TintedLights.Emplace(Light, Light->GetLightColor());
			}
		}
	}
	for (const TPair<TWeakObjectPtr<UPointLightComponent>, FLinearColor>& Pair : TintedLights)
	{
		if (UPointLightComponent* Light = Pair.Key.Get())
		{
			// 明るさは変えず、色だけをシーンの色へ寄せる(一番強い成分を元の明るさにそろえる)
			const float TintPeak = FMath::Max3(Tint.R, Tint.G, Tint.B);
			const float OriginalPeak = FMath::Max3(Pair.Value.R, Pair.Value.G, Pair.Value.B);
			FLinearColor Target = TintPeak > KINDA_SMALL_NUMBER ? FLinearColor(Tint.R, Tint.G, Tint.B) * (OriginalPeak / TintPeak) : Pair.Value;
			FLinearColor Result = Pair.Value + (Target - Pair.Value) * FMath::Clamp(Tint.A, 0.f, 1.f);
			Result.A = 1.f;
			Light->SetLightColor(Result);
		}
	}
}

FName AShooterGameMode::GetStageId() const
{
	return StageData ? StageData->GetFName() : NAME_None;
}

bool AShooterGameMode::HasTutorial() const
{
	return Tutorial != nullptr;
}

bool AShooterGameMode::NeedsTutorial() const
{
	const USettingsSubsystem* Settings = USettingsSubsystem::Get(this);
	return HasTutorial() && Settings && !Settings->IsTutorialDone();
}

void AShooterGameMode::ShowMenus(bool bVisible)
{
	if (MenuBoard)
	{
		MenuBoard->Show(bVisible);
	}
	if (!bVisible)
	{
		if (RetryTarget)
		{
			RetryTarget->Show(false);
		}
		if (SecondTarget)
		{
			SecondTarget->Show(false);
		}
	}
}

void AShooterGameMode::StartMusic()
{
	if (!Music || MusicComponent)
	{
		return;
	}
	// BGM は頭の位置に付けない 2D の音。ループは音アセット側で設定する
	MusicComponent = UGameplayStatics::SpawnSound2D(this, Music, 1.f, 1.f, 0.f, nullptr, false, false);
}

void AShooterGameMode::UpdateMusicForScene()
{
	if (!MusicComponent || !StageData)
	{
		return;
	}
	const bool bBoss = Phase == EShooterPhase::Playing && StageData->Scenes.IsValidIndex(SceneIndex) && StageData->Scenes[SceneIndex].bBossScene;
	USoundBase* Wanted = (bBoss && BossMusic) ? BossMusic.Get() : Music.Get();
	if (Wanted && MusicComponent->Sound != Wanted)
	{
		MusicComponent->SetSound(Wanted);
		MusicComponent->Play();
	}
}

namespace
{
	template <typename T>
	T* FindOrSpawn(UWorld* World, TSubclassOf<T> Class, const FTransform& Base, const FTransform& Offset)
	{
		for (TActorIterator<T> It(World); It; ++It)
		{
			return *It;
		}
		if (!Class)
		{
			return nullptr;
		}
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		return World->SpawnActor<T>(Class, Offset * Base, Params);
	}
}

void AShooterGameMode::SetupActors()
{
	UWorld* World = GetWorld();

	// 基準はプレイヤーの立ち位置(PlayerStart)。向きは水平だけ使う
	PlayerStartTransform = FTransform::Identity;
	for (TActorIterator<APlayerStart> It(World); It; ++It)
	{
		PlayerStartTransform = FTransform(FRotator(0.f, It->GetActorRotation().Yaw, 0.f), It->GetActorLocation());
		break;
	}

	Spawner = FindOrSpawn<AEnemySpawner>(World, SpawnerClass, PlayerStartTransform, FTransform::Identity);
	ScoreBoard = FindOrSpawn<AScoreBoard>(World, ScoreBoardClass, PlayerStartTransform, ScoreBoardOffset);
	GunStand = FindOrSpawn<AGunStand>(World, GunStandClass, PlayerStartTransform, GunStandOffset);
	RetryTarget = FindOrSpawn<ARetryTarget>(World, RetryTargetClass, PlayerStartTransform, RetryTargetOffset);
	MenuBoard = FindOrSpawn<AMenuBoard>(World, MenuBoardClass, PlayerStartTransform, MenuBoardOffset);
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (RetryTargetClass)
		{
			SecondTarget = World->SpawnActor<ARetryTarget>(RetryTargetClass, SecondTargetOffset * PlayerStartTransform, Params);
		}
		if (TutorialClass)
		{
			Tutorial = World->SpawnActor<ATutorialDirector>(TutorialClass, TutorialOffset * PlayerStartTransform, Params);
		}
	}
	if (MenuBoard)
	{
		MenuBoard->SetStageId(GetStageId());
	}
	if (SecondTarget)
	{
		SecondTarget->OnShot.AddDynamic(this, &AShooterGameMode::HandleSecondTarget);
	}
	if (Tutorial)
	{
		Tutorial->OnFinished.AddDynamic(this, &AShooterGameMode::HandleTutorialFinished);
	}

	if (Spawner)
	{
		Spawner->OnSceneCleared.AddDynamic(this, &AShooterGameMode::HandleSceneCleared);
		Spawner->SetDefeatListener(GetGameState<AShooterGameState>(), GET_FUNCTION_NAME_CHECKED(AShooterGameState, HandleEnemyDefeated));
	}
	if (RetryTarget)
	{
		RetryTarget->OnShot.AddDynamic(this, &AShooterGameMode::HandleRetry);
	}
	for (TActorIterator<AGunBase> It(World); It; ++It)
	{
		It->OnGrabbed.AddDynamic(this, &AShooterGameMode::HandleGunGrabbed);
	}
	if (AVRShooterPawn* Pawn = GetPlayerPawn())
	{
		Pawn->OnPlayerDefeated.AddDynamic(this, &AShooterGameMode::HandlePlayerDefeated);
	}

	if (!StageData || StageData->Scenes.Num() == 0)
	{
		UE_LOG(LogProvingNight, Error, TEXT("StageData is not set on %s"), *GetClass()->GetName());
	}
}

AVRShooterPawn* AShooterGameMode::GetPlayerPawn() const
{
	const APlayerController* PC = GetWorld()->GetFirstPlayerController();
	return PC ? Cast<AVRShooterPawn>(PC->GetPawn()) : nullptr;
}

void AShooterGameMode::ShowTitle()
{
	Phase = EShooterPhase::WaitingForStart;
	UpdateMusicForScene();
	ApplySceneTint();
	if (Spawner)
	{
		Spawner->StopScene();
	}
	if (AVRShooterPawn* Pawn = GetPlayerPawn())
	{
		Pawn->SetCanTakeDamage(false);
	}
	if (AShooterGameState* GS = GetGameState<AShooterGameState>())
	{
		GS->ResetAll();
	}
	ShowMenus(false);
	if (MenuBoard)
	{
		MenuBoard->Refresh();
		MenuBoard->Show(true);
	}

	// 版番号はタイトルに出す(設計書 13章)
	const FString Version = GetDefault<UGeneralProjectSettings>()->ProjectVersion;
	FText Message;
	if (!StageData || StageData->Scenes.Num() == 0)
	{
		Message = LOCTEXT("NoStage", "NO STAGE DATA");
	}
	else if (NeedsTutorial())
	{
		// 初回: 銃を掴むとそのままチュートリアルが始まる(設計書 16章)
		Message = LOCTEXT("GrabToTrain", "GRAB THE GUN WITH THE GRIP BUTTON");
	}
	else
	{
		Message = LOCTEXT("ShootToStart", "GRAB THE GUN, THEN SHOOT START");
		if (RetryTarget)
		{
			RetryTarget->SetLabel(LOCTEXT("StartLabel", "START"));
			RetryTarget->Show(true);
		}
		if (SecondTarget && HasTutorial())
		{
			SecondTarget->SetLabel(LOCTEXT("TutorialLabel", "TUTORIAL"));
			SecondTarget->Show(true);
		}
	}
	if (ScoreBoard)
	{
		ScoreBoard->SetHeadline(LOCTEXT("Title", "PROVING NIGHT"), FColor(255, 40, 160));
		ScoreBoard->SetMessage(FText::Format(LOCTEXT("TitleMessage", "{0}     v{1}"), Message, FText::FromString(Version)));
	}
}

void AShooterGameMode::HandleGunGrabbed(AGunBase* Gun)
{
	if (Phase != EShooterPhase::WaitingForStart || !StageData || StageData->Scenes.Num() == 0)
	{
		return;
	}
#if !UE_BUILD_SHIPPING
	// 確認用の自動テストは、掴んだらすぐ始める(-PNAutoTestTutorial ならチュートリアル)
	if (FParse::Param(FCommandLine::Get(), TEXT("PNAutoTest")) && !FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestMenu")))
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestTutorial")) && HasTutorial())
		{
			StartTutorial();
		}
		else
		{
			StartStage();
		}
		return;
	}
#endif
	if (NeedsTutorial())
	{
		StartTutorial();
	}
}

void AShooterGameMode::StartTutorial()
{
	if (!Tutorial)
	{
		return;
	}
	Phase = EShooterPhase::Tutorial;
	ShowMenus(false);
	if (AShooterGameState* GS = GetGameState<AShooterGameState>())
	{
		GS->ResetAll();
	}
	AVRShooterPawn* Pawn = GetPlayerPawn();
	if (Pawn)
	{
		// チュートリアルの弾ではダメージを受けない
		Pawn->SetCanTakeDamage(false);
		Pawn->ResetHealth();
	}
	Tutorial->StartTutorial(Pawn, Spawner, ScoreBoard);
}

void AShooterGameMode::HandleTutorialFinished()
{
	if (Phase != EShooterPhase::Tutorial)
	{
		return;
	}
	if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
	{
		Settings->MarkTutorialDone();
	}
	// 初回はそのままステージ1へ。メニューから選んだときはタイトルへ戻る
	if (bTutorialFromMenu)
	{
		bTutorialFromMenu = false;
		ShowTitle();
	}
	else
	{
		StartStage();
	}
}

void AShooterGameMode::StartStage()
{
	if (!StageData || StageData->Scenes.Num() == 0)
	{
		return;
	}
	ShowMenus(false);
	if (AShooterGameState* GS = GetGameState<AShooterGameState>())
	{
		GS->ResetAll();
	}
	if (AVRShooterPawn* Pawn = GetPlayerPawn())
	{
		Pawn->ResetHealth();
	}
	SceneIndex = 0;
#if !UE_BUILD_SHIPPING
	// 確認用: -PNAutoTestScene=番号(1から)なら、そのシーンから始める
	int32 StartScene = 0;
	if (FParse::Value(FCommandLine::Get(), TEXT("PNAutoTestScene="), StartScene) && StageData->Scenes.IsValidIndex(StartScene - 1))
	{
		SceneIndex = StartScene - 1;
	}
	// 確認用: -PNAutoTestBoss なら最初のボス戦から始める
	if (FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestBoss")))
	{
		for (int32 i = 0; i < StageData->Scenes.Num(); ++i)
		{
			if (StageData->Scenes[i].bBossScene)
			{
				SceneIndex = i;
				break;
			}
		}
	}
#endif
	StartCountdown();
}

void AShooterGameMode::StartCountdown()
{
	Phase = EShooterPhase::Countdown;
	CountdownRemaining = CountdownSeconds;
	// 景色(発光の色合い)は暗転中のここで替える
	ApplySceneTint();
	if (ScoreBoard && StageData->Scenes.IsValidIndex(SceneIndex))
	{
		// 最初のシーンの前は、数行の状況説明を出す(設計書 14章)
		const bool bBriefing = SceneIndex == 0 && !StageData->Briefing.IsEmpty();
		ScoreBoard->SetMessage(bBriefing ? StageData->Briefing : StageData->Scenes[SceneIndex].DisplayName);
		if (StageData->Scenes[SceneIndex].bBossScene && BossAlarmSound)
		{
			UGameplayStatics::PlaySound2D(this, BossAlarmSound);
		}
	}
	TickCountdown();
}

void AShooterGameMode::TickCountdown()
{
	if (CountdownRemaining <= 0)
	{
		BeginScene();
		return;
	}
	if (ScoreBoard)
	{
		ScoreBoard->SetHeadline(FText::AsNumber(CountdownRemaining), FColor(255, 220, 60));
	}
	--CountdownRemaining;
	GetWorldTimerManager().SetTimer(CountdownTimer, this, &AShooterGameMode::TickCountdown, 1.f, false);
}

void AShooterGameMode::BeginScene()
{
	Phase = EShooterPhase::Playing;
	if (ScoreBoard)
	{
		ScoreBoard->SetHeadline(LOCTEXT("Go", "GO"), FColor(80, 255, 120));
		ScoreBoard->SetMessage(StageData->Scenes[SceneIndex].DisplayName);
	}
	AVRShooterPawn* Pawn = GetPlayerPawn();
	if (Pawn)
	{
		Pawn->SetCanTakeDamage(true);
	}
	if (Spawner)
	{
		Spawner->StartScene(StageData->Scenes[SceneIndex], Pawn);
	}
	UpdateMusicForScene();
}

void AShooterGameMode::HandleSceneCleared()
{
	if (Phase != EShooterPhase::Playing)
	{
		return;
	}
	if (AVRShooterPawn* Pawn = GetPlayerPawn())
	{
		Pawn->SetCanTakeDamage(false);
	}

	++SceneIndex;
	if (!StageData->Scenes.IsValidIndex(SceneIndex))
	{
		ShowResult(true);
		return;
	}

	// 暗転して次のシーンへ。カメラは動かさず、色だけ暗くする
	Phase = EShooterPhase::SceneTransition;
	if (ScoreBoard)
	{
		ScoreBoard->SetHeadline(LOCTEXT("SceneClear", "SCENE CLEAR"), FColor(80, 255, 120));
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(0.f, 1.f, SceneTransitionTime * 0.5f, FLinearColor::Black, false, true);
		}
	}
	GetWorldTimerManager().SetTimer(TransitionTimer, this, &AShooterGameMode::FadeOutDone, SceneTransitionTime * 0.5f, false);
}

void AShooterGameMode::FadeOutDone()
{
	// 暗転中に体力を一部回復する(景色の色合いは次の StartCountdown で替える)
	if (AVRShooterPawn* Pawn = GetPlayerPawn())
	{
		Pawn->Heal(SceneClearHeal);
	}
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (PC->PlayerCameraManager)
		{
			PC->PlayerCameraManager->StartCameraFade(1.f, 0.f, SceneTransitionTime * 0.5f, FLinearColor::Black, false, false);
		}
	}
	StartCountdown();
}

void AShooterGameMode::HandlePlayerDefeated()
{
	if (Phase != EShooterPhase::Playing)
	{
		return;
	}
	ShowResult(false);
}

void AShooterGameMode::ShowResult(bool bCleared)
{
	Phase = bCleared ? EShooterPhase::StageClear : EShooterPhase::GameOver;
	UpdateMusicForScene();
	GetWorldTimerManager().ClearTimer(CountdownTimer);
	if (Spawner)
	{
		Spawner->StopScene();
	}
	AVRShooterPawn* Pawn = GetPlayerPawn();
	if (Pawn)
	{
		Pawn->SetCanTakeDamage(false);
	}

	AShooterGameState* GS = GetGameState<AShooterGameState>();
	int32 Bonus = 0;
	if (bCleared && GS && Pawn)
	{
		Bonus = GS->AddClearBonus(Pawn->GetHealth());
	}

	if (ScoreBoard && GS)
	{
		ScoreBoard->SetHeadline(bCleared ? LOCTEXT("StageClear", "STAGE CLEAR") : LOCTEXT("GameOver", "GAME OVER"),
			bCleared ? FColor(80, 255, 120) : FColor(255, 60, 50));
		ScoreBoard->SetMessage(FText::Format(LOCTEXT("Result", "SCORE {0}   ACCURACY {1}%   MAX COMBO {2}   BONUS {3}"),
			FText::AsNumber(GS->GetScore()),
			FText::AsNumber(FMath::RoundToInt(GS->GetAccuracy() * 100.f)),
			FText::AsNumber(GS->GetMaxCombo()),
			FText::AsNumber(Bonus)));
	}
	// ハイスコアに記録する(設計書 12章)
	int32 Rank = 0;
	if (GS)
	{
		if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
		{
			Rank = Settings->AddHighScore(GetStageId(), GS->GetScore(), GS->GetAccuracy(), bCleared);
		}
	}
	if (MenuBoard)
	{
		MenuBoard->Refresh(Rank);
	}
	if (ScoreBoard && Rank > 0)
	{
		ScoreBoard->SetHeadline(FText::Format(LOCTEXT("NewRecord", "{0}  NEW RECORD #{1}"),
			bCleared ? LOCTEXT("StageClearShort", "CLEAR") : LOCTEXT("GameOverShort", "GAME OVER"), FText::AsNumber(Rank)),
			bCleared ? FColor(80, 255, 120) : FColor(255, 60, 50));
	}
	UE_LOG(LogProvingNight, Log, TEXT("Result: %s score=%d rank=%d"), bCleared ? TEXT("CLEAR") : TEXT("GAME OVER"), GS ? GS->GetScore() : 0, Rank);

	GetWorldTimerManager().SetTimer(RetryTimer, this, &AShooterGameMode::ShowRetry, RetryShowDelay, false);
}

void AShooterGameMode::ShowRetry()
{
	if (RetryTarget)
	{
		RetryTarget->SetLabel(LOCTEXT("RetryLabel", "RETRY"));
		RetryTarget->Show(true);
	}
	if (SecondTarget)
	{
		SecondTarget->SetLabel(LOCTEXT("TitleLabel", "TITLE"));
		SecondTarget->Show(true);
	}
	if (MenuBoard)
	{
		MenuBoard->Show(true);
	}
}

void AShooterGameMode::HandleSecondTarget()
{
	if (SecondTarget)
	{
		SecondTarget->Show(false);
	}
	if (RetryTarget)
	{
		RetryTarget->Show(false);
	}
	if (Phase == EShooterPhase::WaitingForStart)
	{
		bTutorialFromMenu = true;
		StartTutorial();
	}
	else if (Phase == EShooterPhase::StageClear || Phase == EShooterPhase::GameOver)
	{
		ShowTitle();
	}
}

void AShooterGameMode::HandleRetry()
{
	if (Phase != EShooterPhase::StageClear && Phase != EShooterPhase::GameOver && Phase != EShooterPhase::WaitingForStart)
	{
		return;
	}
	// レベルを読み直さずに最初のシーンからやり直す(VR で読み込み画面を挟まない)
	StartStage();
}

#undef LOCTEXT_NAMESPACE
