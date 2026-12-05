#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "ShooterGameMode.generated.h"

class UStageDataAsset;
class AEnemySpawner;
class AScoreBoard;
class AGunStand;
class AGunBase;
class ARetryTarget;
class AVRShooterPawn;
class USoundBase;
class UAudioComponent;

UENUM(BlueprintType)
enum class EShooterPhase : uint8
{
	WaitingForStart,  // タイトル: 銃を掴むと開始
	Countdown,        // シーン開始前の3秒
	Playing,          // 戦闘中
	SceneTransition,  // シーンクリア後の暗転
	StageClear,       // ステージクリア(リザルト)
	GameOver          // 体力0(リザルト)
};

/**
 * シーン進行と勝敗判定(設計書 2章・7章)。
 * スポナー・得点板・銃の台・再挑戦の標的は、レベルに置いてあればそれを使い、なければプレイヤーの立ち位置を基準に置く
 */
UCLASS()
class PROVINGNIGHT_API AShooterGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AShooterGameMode();

	virtual void StartPlay() override;

	UFUNCTION(BlueprintCallable, Category = "Game")
	EShooterPhase GetPhase() const { return Phase; }

protected:
	/** 遊ぶステージ */
	UPROPERTY(EditDefaultsOnly, Category = "Game")
	TObjectPtr<UStageDataAsset> StageData;

	/** シーン開始前のカウントダウン(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Game", meta = (ClampMin = "0"))
	int32 CountdownSeconds = 3;

	/** シーンクリア後の暗転(秒)。半分で暗くなり、半分で明るくなる */
	UPROPERTY(EditDefaultsOnly, Category = "Game", meta = (ClampMin = "0.1"))
	float SceneTransitionTime = 2.f;

	/** シーンクリアで回復する体力 */
	UPROPERTY(EditDefaultsOnly, Category = "Game", meta = (ClampMin = "0"))
	float SceneClearHeal = 30.f;

	/** リザルトから再挑戦の標的を出すまで(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Game", meta = (ClampMin = "0"))
	float RetryShowDelay = 2.f;

	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	TSubclassOf<AEnemySpawner> SpawnerClass;

	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	TSubclassOf<AScoreBoard> ScoreBoardClass;

	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	TSubclassOf<AGunStand> GunStandClass;

	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	TSubclassOf<ARetryTarget> RetryTargetClass;

	/** レベルに置いていないときの位置(プレイヤーの立ち位置からの相対、cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	FTransform ScoreBoardOffset = FTransform(FRotator::ZeroRotator, FVector(2500.f, 0.f, 500.f));

	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	FTransform GunStandOffset = FTransform(FRotator::ZeroRotator, FVector(35.f, 0.f, 0.f));

	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	FTransform RetryTargetOffset = FTransform(FRotator(0.f, 180.f, 0.f), FVector(500.f, 0.f, 150.f));

	/** BGM(ループする音)。ゲーム開始から流し続ける。未設定なら流さない */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Sound")
	TObjectPtr<USoundBase> Music;

	/** ボス戦の BGM。未設定なら通常の BGM のまま */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Sound")
	TObjectPtr<USoundBase> BossMusic;

	/** BGM の音量(設計書 15章の初期値 60) */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Sound", meta = (ClampMin = "0", ClampMax = "1"))
	float MusicVolume = 0.6f;

private:
	void SetupActors();
	void StartMusic();
	/** 今のシーンに合った BGM に替える(同じ曲なら何もしない) */
	void UpdateMusicForScene();

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> MusicComponent;

	AVRShooterPawn* GetPlayerPawn() const;

	UFUNCTION()
	void HandleGunGrabbed(AGunBase* Gun);

	UFUNCTION()
	void HandleSceneCleared();

	UFUNCTION()
	void HandlePlayerDefeated();

	UFUNCTION()
	void HandleRetry();

	void StartCountdown();
	void TickCountdown();
	void BeginScene();
	void FadeOutDone();
	void ShowResult(bool bCleared);
	void ShowRetry();
	void ShowTitle();

	UPROPERTY(Transient)
	TObjectPtr<AEnemySpawner> Spawner;

	UPROPERTY(Transient)
	TObjectPtr<AScoreBoard> ScoreBoard;

	UPROPERTY(Transient)
	TObjectPtr<AGunStand> GunStand;

	UPROPERTY(Transient)
	TObjectPtr<ARetryTarget> RetryTarget;

	EShooterPhase Phase = EShooterPhase::WaitingForStart;
	int32 SceneIndex = 0;
	int32 CountdownRemaining = 0;
	FTransform PlayerStartTransform;
	FTimerHandle CountdownTimer;
	FTimerHandle TransitionTimer;
	FTimerHandle RetryTimer;
};
