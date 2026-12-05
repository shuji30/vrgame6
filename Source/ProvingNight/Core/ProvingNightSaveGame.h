#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "ProvingNightSaveGame.generated.h"

/** ハイスコア1件(設計書 12章: スコア、命中率、日付) */
USTRUCT(BlueprintType)
struct FHighScoreEntry
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	int32 Score = 0;

	/** 命中率(0〜1) */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	float Accuracy = 0.f;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	FDateTime Date;

	/** ステージクリアしたか(GAME OVER の記録と見分ける) */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	bool bCleared = false;
};

/** ステージごとのハイスコア(上位から並べる) */
USTRUCT(BlueprintType)
struct FStageHighScores
{
	GENERATED_BODY()

	/** ステージの名前(StageDataAsset のアセット名) */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	FName StageId;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	TArray<FHighScoreEntry> Entries;
};

/** プレイヤーの設定(設計書 12章)。初期値は12章の表のとおり */
USTRUCT(BlueprintType)
struct FPlayerSettings
{
	GENERATED_BODY()

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	bool bLeftHanded = false;

	/** 座って遊ぶ(目の高さを補正する) */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	bool bSeated = false;

	/** 簡易リロード(銃を腰に下げると自動で装填する) */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	bool bSimpleReload = false;

	/** 効果音とBGMの音量(0〜100) */
	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	int32 EffectsVolume = 80;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	int32 MusicVolume = 60;

	UPROPERTY(SaveGame, BlueprintReadOnly, Category = "Save")
	bool bHaptics = true;
};

/** 設定とハイスコアを1スロットにまとめて保存する(設計書 12章)。プレイ途中の中断セーブは持たない */
UCLASS()
class PROVINGNIGHT_API UProvingNightSaveGame : public USaveGame
{
	GENERATED_BODY()

public:
	UPROPERTY(SaveGame)
	FPlayerSettings Settings;

	/** チュートリアルを最後まで終えたか(設計書 16章) */
	UPROPERTY(SaveGame)
	bool bTutorialDone = false;

	UPROPERTY(SaveGame)
	TArray<FStageHighScores> HighScores;
};
