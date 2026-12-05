#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "TutorialDirector.generated.h"

class AEnemyBase;
class AEnemySpawner;
class AScoreBoard;
class AVRShooterPawn;
class AGunBase;
class UTextRenderComponent;
class USoundBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnTutorialFinished);

UENUM()
enum class ETutorialStep : uint8
{
	None,
	Shoot,     // 固定ターゲットを3つ撃つ
	Reload,    // 撃ち切ってリロードする
	Bullseye,  // 弱点の中心を撃つ
	Blue,      // 青い標的を見送る
	LockOn,    // 輪が赤くなる前にドローンを撃つ
	Done
};

/**
 * チュートリアル(設計書 16章)。手順を1つずつ出し、できるまで先に進まない。
 * 説明の文字は画面に貼らず、標的の上の空間に出す(このアクターの位置)。チュートリアル中は被弾しない
 */
UCLASS()
class PROVINGNIGHT_API ATutorialDirector : public AActor
{
	GENERATED_BODY()

public:
	ATutorialDirector();

	void StartTutorial(AVRShooterPawn* InPawn, AEnemySpawner* InSpawner, AScoreBoard* InBoard);

	/** 途中でやめる(出ている敵は下げる) */
	void StopTutorial();

	bool IsRunning() const { return Step != ETutorialStep::None; }

	UPROPERTY(BlueprintAssignable, Category = "Tutorial")
	FOnTutorialFinished OnFinished;

protected:
	UPROPERTY(VisibleAnywhere, Category = "Tutorial")
	TObjectPtr<UTextRenderComponent> Hint;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	TSubclassOf<AEnemyBase> TargetClass;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	TSubclassOf<AEnemyBase> BlueTargetClass;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	TSubclassOf<AEnemyBase> DroneClass;

	/** 手順が進んだときの音 */
	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	TObjectPtr<USoundBase> StepSound;

	/** 状態を見る間隔(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Tutorial", meta = (ClampMin = "0.05"))
	float CheckInterval = 0.2f;

	/** 1つできてから次の手順を出すまで(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Tutorial", meta = (ClampMin = "0"))
	float StepPause = 1.5f;

	/** 最初の手順で出す標的の向き(正面からの角度、度) */
	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	TArray<float> ShootTargetAngles = { -20.f, 0.f, 20.f };

	/** 標的の距離と高さ(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	float TargetDistance = 700.f;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	float TargetHeight = 140.f;

	/** ドローンが出る距離、止まる距離、高さ(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	float DroneSpawnDistance = 2000.f;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	float DroneHoldDistance = 900.f;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	float DroneHeight = 250.f;

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	FColor HintColor = FColor(0, 220, 255);

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	FColor GoodColor = FColor(80, 255, 120);

	UPROPERTY(EditDefaultsOnly, Category = "Tutorial")
	FColor WarnColor = FColor(255, 160, 40);

private:
	void BeginStep(ETutorialStep NewStep);
	void Advance();
	void Check();
	void CheckReload();
	void SetHint(const FString& Text, const FColor& Color);
	AEnemyBase* SpawnTutorialEnemy(TSubclassOf<AEnemyBase> Class, float Angle, float SpawnDistance, float HoldDistance, float Height, bool bKeep);
	void ClearEnemies();

	UFUNCTION()
	void HandleEnemyDefeated(AEnemyBase* Enemy, int32 Score, bool bBullseye);

	TWeakObjectPtr<AVRShooterPawn> Pawn;
	TWeakObjectPtr<AEnemySpawner> Spawner;
	TWeakObjectPtr<AScoreBoard> Board;

	UPROPERTY(Transient)
	TArray<TObjectPtr<AEnemyBase>> Spawned;

	/** リロードの手順で撃ち切った銃 */
	TWeakObjectPtr<AGunBase> EmptiedGun;

	ETutorialStep Step = ETutorialStep::None;
	int32 Defeated = 0;
	bool bBullseyeHit = false;
	bool bMissedCenter = false;
	bool bBlueShot = false;
	bool bWaiting = false;
	FTimerHandle CheckTimer;
	FTimerHandle PauseTimer;
};
