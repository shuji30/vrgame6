#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameStateBase.h"
#include "ShooterGameState.generated.h"

class AEnemyBase;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnScoreChanged);

/** スコアとコンボを持つ(設計書 2章・7章) */
UCLASS()
class PROVINGNIGHT_API AShooterGameState : public AGameStateBase
{
	GENERATED_BODY()

public:
	/** 敵の撃破通知(AEnemyBase::OnDefeated につなぐ) */
	UFUNCTION()
	void HandleEnemyDefeated(AEnemyBase* Enemy, int32 BaseScore, bool bBullseye);

	/** 撃った数と当たった数(命中率) */
	void RegisterShot(bool bHit);

	/** 被弾でコンボを切る */
	void ResetCombo();

	/** クリアボーナスを足し、足した点を返す */
	int32 AddClearBonus(float RemainingHealth);

	void ResetAll();

	UFUNCTION(BlueprintCallable, Category = "Score")
	int32 GetScore() const { return Score; }

	UFUNCTION(BlueprintCallable, Category = "Score")
	int32 GetComboMultiplier() const;

	UFUNCTION(BlueprintCallable, Category = "Score")
	int32 GetMaxCombo() const { return MaxCombo; }

	/** 命中率(0〜1) */
	UFUNCTION(BlueprintCallable, Category = "Score")
	float GetAccuracy() const;

	/** 最後に入った点と、それがブルズアイだったか(表示用) */
	int32 GetLastAwarded() const { return LastAwarded; }
	bool WasLastBullseye() const { return bLastBullseye; }

	UPROPERTY(BlueprintAssignable, Category = "Score")
	FOnScoreChanged OnScoreChanged;

protected:
	/** この秒数以内の連続撃破でコンボが続く */
	UPROPERTY(EditDefaultsOnly, Category = "Score", meta = (ClampMin = "0.1"))
	float ComboWindow = 3.f;

	/** コンボ倍率の上限 */
	UPROPERTY(EditDefaultsOnly, Category = "Score", meta = (ClampMin = "1"))
	int32 MaxComboMultiplier = 4;

	/** 残り体力1につき足す点 */
	UPROPERTY(EditDefaultsOnly, Category = "Score")
	float BonusPerHealth = 20.f;

	/** 命中率100%のときに足す点 */
	UPROPERTY(EditDefaultsOnly, Category = "Score")
	float BonusForFullAccuracy = 3000.f;

private:
	int32 Score = 0;
	int32 Combo = 0;
	int32 MaxCombo = 0;
	int32 ShotsFired = 0;
	int32 ShotsHit = 0;
	int32 LastAwarded = 0;
	bool bLastBullseye = false;
	double LastKillTime = -1000.0;
};
