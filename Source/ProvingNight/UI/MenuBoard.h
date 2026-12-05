#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/Damageable.h"
#include "MenuBoard.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;
class USoundBase;

/**
 * 設定とハイスコアの板(設計書 5章・12章)。タイトルとリザルトのときだけ、正面の左に出す。
 * 各行の左右の丸い的を撃つと値が変わる(銃を持ったまま選べるように、メニューもレーザーではなく射撃で選ぶ)
 */
UCLASS()
class PROVINGNIGHT_API AMenuBoard : public AActor, public IDamageable
{
	GENERATED_BODY()

public:
	AMenuBoard();

	void Show(bool bVisible);

	/** ハイスコアを出すステージ */
	void SetStageId(FName InStageId);

	/** 設定とハイスコアを読み直す。NewRank が1以上なら、その順位の行を目立たせる */
	void Refresh(int32 NewRank = 0);

	virtual bool ReceiveShot_Implementation(const FShotHitInfo& Hit) override;

	/** ボタンの位置(確認用の自動テストが狙う)。番号は 行 × 2 + (右なら1) */
	FVector GetButtonLocation(int32 Index) const;

	/** 行の数(利き手、姿勢、リロード、効果音、BGM、振動) */
	static constexpr int32 NumRows = 6;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

	UPROPERTY(VisibleAnywhere, Category = "Menu")
	TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Menu")
	TObjectPtr<UTextRenderComponent> SettingsTitle;

	UPROPERTY(VisibleAnywhere, Category = "Menu")
	TArray<TObjectPtr<UTextRenderComponent>> RowLabels;

	UPROPERTY(VisibleAnywhere, Category = "Menu")
	TArray<TObjectPtr<UTextRenderComponent>> RowValues;

	/** 行ごとに左(減らす)と右(増やす)の2つ。番号は 行 × 2 + (右なら1) */
	UPROPERTY(VisibleAnywhere, Category = "Menu")
	TArray<TObjectPtr<UStaticMeshComponent>> Buttons;

	UPROPERTY(VisibleAnywhere, Category = "Menu")
	TObjectPtr<UTextRenderComponent> ScoresTitle;

	UPROPERTY(VisibleAnywhere, Category = "Menu")
	TArray<TObjectPtr<UTextRenderComponent>> ScoreLines;

	/** 値を変えたときの音 */
	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	TObjectPtr<USoundBase> ClickSound;

	/** 音量の1押しの変化(0〜100) */
	UPROPERTY(EditDefaultsOnly, Category = "Menu", meta = (ClampMin = "1", ClampMax = "50"))
	int32 VolumeStep = 10;

	/** 続けて撃ったときに受け付けない時間(秒)。連射やショットガンの粒で何度も変わらないようにする */
	UPROPERTY(EditDefaultsOnly, Category = "Menu", meta = (ClampMin = "0"))
	float PressCooldown = 0.25f;

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	FLinearColor PanelColor = FLinearColor(0.01f, 0.012f, 0.02f);

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	FLinearColor ButtonColor = FLinearColor(0.f, 0.6f, 0.9f);

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	FColor LabelColor = FColor(200, 200, 210);

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	FColor ValueColor = FColor(0, 220, 255);

	UPROPERTY(EditDefaultsOnly, Category = "Menu")
	FColor NewRecordColor = FColor(255, 200, 0);

private:
	void ChangeRow(int32 Row, int32 Direction);
	void HandleSettingsChanged();

	FName StageId;
	int32 HighlightRank = 0;
	bool bShown = false;
	double LastPressTime = -1000.0;
	FDelegateHandle SettingsHandle;
};
