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
class AMenuBoard;
class ATutorialDirector;
class USoundClass;
class USoundMix;
class UMaterialParameterCollection;

UENUM(BlueprintType)
enum class EShooterPhase : uint8
{
	WaitingForStart,  // タイトル: 銃を掴み、START の的を撃つと開始(初回は掴むとチュートリアル)
	Tutorial,         // チュートリアル(設計書 16章)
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
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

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

	/** 2つ目の選択の的(タイトルの TUTORIAL、リザルトの TITLE)。正面の右寄り */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	FTransform SecondTargetOffset = FTransform(FRotator(0.f, 195.f, 0.f), FVector(500.f, 260.f, 150.f));

	/** 設定とハイスコアの板(タイトルとリザルトだけ出す)。正面の左。X がプレイヤーから離れる向き */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	TSubclassOf<AMenuBoard> MenuBoardClass;

	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	FTransform MenuBoardOffset = FTransform(FRotator(0.f, -40.f, 0.f), FVector(330.f, -330.f, 210.f));

	/** チュートリアルの進行役。未設定ならチュートリアルなし(追跡戦など) */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	TSubclassOf<ATutorialDirector> TutorialClass;

	/** チュートリアルの説明を出す位置(標的の上) */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Actors")
	FTransform TutorialOffset = FTransform(FRotator::ZeroRotator, FVector(600.f, 0.f, 205.f));

	/** 効果音の音量を設定で変えるための音の分類とミックス(BGM はこの分類に入れない) */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Sound")
	TObjectPtr<USoundClass> EffectsSoundClass;

	UPROPERTY(EditDefaultsOnly, Category = "Game|Sound")
	TObjectPtr<USoundMix> VolumeSoundMix;

	/** ボス戦の前の暗転で鳴らす警報(設計書 14章「シーン3の終わりに警報が鳴り」) */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Sound")
	TObjectPtr<USoundBase> BossAlarmSound;

	/** 射撃場の発光の色合いを持つパラメータコレクション(シーンごとに SceneTint を替える) */
	UPROPERTY(EditDefaultsOnly, Category = "Game|Scene")
	TObjectPtr<UMaterialParameterCollection> RangeParameters;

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

	UFUNCTION()
	void HandleSecondTarget();

	UFUNCTION()
	void HandleTutorialFinished();

	/** ステージを最初のシーンから始める(タイトルの START とリザルトの RETRY) */
	void StartStage();
	void StartTutorial();
	bool HasTutorial() const;
	bool NeedsTutorial() const;
	void ApplyAudioSettings();
	void ApplySceneTint();
	void ShowMenus(bool bVisible);
	FName GetStageId() const;

	UPROPERTY(Transient)
	TObjectPtr<ARetryTarget> SecondTarget;

	UPROPERTY(Transient)
	TObjectPtr<AMenuBoard> MenuBoard;

	UPROPERTY(Transient)
	TObjectPtr<ATutorialDirector> Tutorial;

	/** 2回目以降に TUTORIAL の的から始めたチュートリアル(終わったらタイトルへ戻る) */
	bool bTutorialFromMenu = false;
	bool bSoundMixPushed = false;

	/** 色合いを替える照明(レベルの点光源)と元の色。最初に替えるときに集める */
	TArray<TPair<TWeakObjectPtr<class UPointLightComponent>, FLinearColor>> TintedLights;
	bool bTintedLightsCollected = false;
	FDelegateHandle SettingsHandle;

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
