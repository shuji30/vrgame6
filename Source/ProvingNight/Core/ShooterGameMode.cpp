#include "Core/ShooterGameMode.h"
#include "Core/ShooterGameState.h"
#include "Core/VRShooterPawn.h"
#include "Data/StageDataAsset.h"
#include "Enemies/EnemySpawner.h"
#include "UI/ScoreBoard.h"
#include "UI/RetryTarget.h"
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
}

void AShooterGameMode::StartPlay()
{
	Super::StartPlay();
	SetupActors();
	StartMusic();
	ShowTitle();
}

void AShooterGameMode::StartMusic()
{
	if (!Music || MusicComponent)
	{
		return;
	}
	// BGM は頭の位置に付けない 2D の音。ループは音アセット側で設定する
	MusicComponent = UGameplayStatics::SpawnSound2D(this, Music, MusicVolume, 1.f, 0.f, nullptr, false, false);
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
	if (ScoreBoard)
	{
		ScoreBoard->SetHeadline(LOCTEXT("Title", "PROVING NIGHT"), FColor(255, 40, 160));
		ScoreBoard->SetMessage(StageData && StageData->Scenes.Num() > 0
			? LOCTEXT("GrabToStart", "GRAB THE GUN TO START")
			: LOCTEXT("NoStage", "NO STAGE DATA"));
	}
}

void AShooterGameMode::HandleGunGrabbed(AGunBase* Gun)
{
	if (Phase != EShooterPhase::WaitingForStart || !StageData || StageData->Scenes.Num() == 0)
	{
		return;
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
	if (AShooterGameState* GS = GetGameState<AShooterGameState>())
	{
		GS->ResetAll();
	}
	StartCountdown();
}

void AShooterGameMode::StartCountdown()
{
	Phase = EShooterPhase::Countdown;
	CountdownRemaining = CountdownSeconds;
	if (ScoreBoard && StageData->Scenes.IsValidIndex(SceneIndex))
	{
		ScoreBoard->SetMessage(StageData->Scenes[SceneIndex].DisplayName);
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
	// 暗転中に体力を一部回復する(背景の差し替えはベータで足す)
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
	UE_LOG(LogProvingNight, Log, TEXT("Result: %s score=%d"), bCleared ? TEXT("CLEAR") : TEXT("GAME OVER"), GS ? GS->GetScore() : 0);

	GetWorldTimerManager().SetTimer(RetryTimer, this, &AShooterGameMode::ShowRetry, RetryShowDelay, false);
}

void AShooterGameMode::ShowRetry()
{
	if (RetryTarget)
	{
		RetryTarget->Show(true);
	}
}

void AShooterGameMode::HandleRetry()
{
	if (Phase != EShooterPhase::StageClear && Phase != EShooterPhase::GameOver)
	{
		return;
	}
	// レベルを読み直さずに最初のシーンからやり直す(VR で読み込み画面を挟まない)
	if (AShooterGameState* GS = GetGameState<AShooterGameState>())
	{
		GS->ResetAll();
	}
	if (AVRShooterPawn* Pawn = GetPlayerPawn())
	{
		Pawn->ResetHealth();
	}
	SceneIndex = 0;
	StartCountdown();
}

#undef LOCTEXT_NAMESPACE
