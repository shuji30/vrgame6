#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "EnemyDataAsset.generated.h"

/** 敵1種類分の値(設計書 4章・7章・11章) */
USTRUCT(BlueprintType)
struct FEnemyStats
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "1"))
	float MaxHealth = 25.f;

	/** 基礎点 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy")
	int32 BaseScore = 100;

	/** 弱点に当たったときのダメージ倍率 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "1"))
	float WeakpointDamageMultiplier = 2.f;

	/** 弱点で撃破したときの得点倍率(ブルズアイ) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "1"))
	float BullseyeScoreMultiplier = 2.f;

	/** 移動速度(cm/秒) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "0"))
	float MoveSpeed = 300.f;

	/** 出現してから引っ込むまでの時間(秒)。0 なら引っ込まない */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy", meta = (ClampMin = "0"))
	float LifeTime = 0.f;

	/** 攻撃と攻撃の間(秒)。0 なら攻撃しない */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Attack", meta = (ClampMin = "0"))
	float AttackInterval = 0.f;

	/** 攻撃間隔のばらつき(秒、±) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Attack", meta = (ClampMin = "0"))
	float AttackIntervalRandom = 1.f;

	/** ロックオンサイトの猶予(秒)。輪が縮み切ると撃つ */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Attack", meta = (ClampMin = "0.1"))
	float AttackWarningTime = 2.f;

	/** 敵弾の速度(cm/秒)。目で見て避けられる秒速5〜8m */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Attack", meta = (ClampMin = "1"))
	float ProjectileSpeed = 650.f;

	/** 敵弾のダメージ */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Enemy|Attack", meta = (ClampMin = "0"))
	float ProjectileDamage = 10.f;
};

/** 敵の値を Data Asset として持つ。敵のクラスに割り当てると、クラス側の初期値より優先する */
UCLASS(BlueprintType)
class PROVINGNIGHT_API UEnemyDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Enemy", meta = (ShowOnlyInnerProperties))
	FEnemyStats Stats;
};
