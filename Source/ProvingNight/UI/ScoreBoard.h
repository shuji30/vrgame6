#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScoreBoard.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

/** 正面奥の壁のスコア・コンボ表示(設計書 5章)。進行の案内もここに出す */
UCLASS()
class PROVINGNIGHT_API AScoreBoard : public AActor
{
	GENERATED_BODY()

public:
	AScoreBoard();

	/** 大きい見出し(タイトル、カウントダウン、GAME OVER など) */
	void SetHeadline(const FText& Text, const FColor& Color);

	/** 見出しの下の案内 */
	void SetMessage(const FText& Text);

	/** 得点とコンボを GameState から読み直す */
	UFUNCTION()
	void RefreshScore();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Board")
	TObjectPtr<UStaticMeshComponent> Panel;

	UPROPERTY(VisibleAnywhere, Category = "Board")
	TObjectPtr<UTextRenderComponent> HeadlineText;

	UPROPERTY(VisibleAnywhere, Category = "Board")
	TObjectPtr<UTextRenderComponent> MessageText;

	UPROPERTY(VisibleAnywhere, Category = "Board")
	TObjectPtr<UTextRenderComponent> ScoreText;

	UPROPERTY(VisibleAnywhere, Category = "Board")
	TObjectPtr<UTextRenderComponent> ComboText;

	UPROPERTY(VisibleAnywhere, Category = "Board")
	TObjectPtr<UTextRenderComponent> LastScoreText;

	UPROPERTY(EditDefaultsOnly, Category = "Board")
	FLinearColor PanelColor = FLinearColor(0.01f, 0.012f, 0.02f);

	UPROPERTY(EditDefaultsOnly, Category = "Board")
	FColor ScoreColor = FColor(0, 220, 255);

	UPROPERTY(EditDefaultsOnly, Category = "Board")
	FColor BullseyeColor = FColor(255, 200, 0);
};
