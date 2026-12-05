#pragma once

#include "CoreMinimal.h"
#include "Subsystems/GameInstanceSubsystem.h"
#include "Core/ProvingNightSaveGame.h"
#include "SettingsSubsystem.generated.h"

DECLARE_MULTICAST_DELEGATE(FOnPlayerSettingsChanged);

/**
 * 設定とハイスコアの読み書き(設計書 12章)。起動時に SaveGame の1スロットを読み、変えるたびに書き込む。
 * どこからでも Get(this) で取れる
 */
UCLASS()
class PROVINGNIGHT_API USettingsSubsystem : public UGameInstanceSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;

	static USettingsSubsystem* Get(const UObject* WorldContext);

	const FPlayerSettings& GetSettings() const { return Data->Settings; }

	/** 設定を置き換えて保存し、変更を知らせる */
	void SetSettings(const FPlayerSettings& NewSettings);

	bool IsTutorialDone() const { return Data->bTutorialDone; }
	void MarkTutorialDone();

	/** 記録を足し、上位5件に入ったら順位(1から)、入らなければ0を返す */
	int32 AddHighScore(FName StageId, int32 Score, float Accuracy, bool bCleared);

	/** そのステージの記録(上位から) */
	TArray<FHighScoreEntry> GetHighScores(FName StageId) const;

	/** 設定が変わったとき(Pawn、銃、音量が受け取る) */
	FOnPlayerSettingsChanged OnSettingsChanged;

	/** 1ステージで残す記録の数 */
	static constexpr int32 MaxHighScores = 5;

private:
	void Save();

	UPROPERTY(Transient)
	TObjectPtr<UProvingNightSaveGame> Data;

	/** 確認用の自動テストでは書き込まない(実際の記録と設定を汚さない) */
	bool bReadOnly = false;
};
