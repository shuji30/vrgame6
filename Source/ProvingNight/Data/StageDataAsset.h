#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "StageDataAsset.generated.h"

class AEnemyBase;

/**
 * 敵1体の出現指定。位置はプレイヤーの立ち位置(スポナーの位置と向き)からの極座標で持つ(設計書 11章)
 */
USTRUCT(BlueprintType)
struct FEnemySpawnEntry
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn")
	TSubclassOf<AEnemyBase> EnemyClass;

	/** 正面からの角度(度)。右が正。正面180度に収めるため ±80 まで */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "-80", ClampMax = "80"))
	float AngleDegrees = 0.f;

	/** 出現する距離(cm) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "100"))
	float SpawnDistance = 1000.f;

	/** 停止する距離(cm)。0 なら出現位置で止まる(ドローンは 600〜1000) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0"))
	float HoldDistance = 0.f;

	/** 床からの高さ(cm)。射撃場は 50〜400。追跡戦の車は路面の -60 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "-200", ClampMax = "800"))
	float Height = 150.f;

	/** 前の敵が出てからの待ち時間(秒) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Spawn", meta = (ClampMin = "0"))
	float Delay = 1.f;
};

/** シーン1つ分の定義 */
USTRUCT(BlueprintType)
struct FStageSceneDefinition
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
	FText DisplayName;

	/** 同時に出ている敵の上限 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene", meta = (ClampMin = "1"))
	int32 MaxConcurrent = 3;

	/** 上から順に出す */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
	TArray<FEnemySpawnEntry> Entries;

	/** ボス戦(BGM をボス戦の曲に替える。設計書 15章) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
	bool bBossScene = false;

	/**
	 * 暗転のあいだに切り替える、射撃場の発光と照明の色(設計書 2章「周囲の景色が切り替わる」)。
	 * RGB が寄せる色、A が寄せる強さ(0 なら元の色のまま、1 ならこの色)
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Scene")
	FLinearColor GlowTint = FLinearColor(1.f, 1.f, 1.f, 0.f);
};

/** ステージ1つ分の定義(設計書 7章・11章) */
UCLASS(BlueprintType)
class PROVINGNIGHT_API UStageDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stage")
	FText StageName;

	/** ステージ開始のカウントダウン中に出す数行の状況説明(設計書 14章「伝え方」) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stage", meta = (MultiLine = true))
	FText Briefing;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Stage")
	TArray<FStageSceneDefinition> Scenes;
};
