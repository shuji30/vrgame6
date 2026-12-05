#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/Damageable.h"
#include "LevelTravelTarget.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

/**
 * 撃つと別のステージ(マップ)へ移る標的(設計書 23章)。VR の中で銃のまま選べるようにする。
 * 戦闘中に誤って撃たないよう、カウントダウン中とリザルト(クリア・ゲームオーバー)のときだけ出る
 */
UCLASS()
class PROVINGNIGHT_API ALevelTravelTarget : public AActor, public IDamageable
{
	GENERATED_BODY()

public:
	ALevelTravelTarget();

	virtual bool ReceiveShot_Implementation(const FShotHitInfo& Hit) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<UStaticMeshComponent> Disc;

	UPROPERTY(VisibleAnywhere, Category = "Travel")
	TObjectPtr<UTextRenderComponent> Label;

	/** 移る先のマップ(例: /Game/Maps/L_ChaseTest) */
	UPROPERTY(EditAnywhere, Category = "Travel")
	FName LevelName;

	UPROPERTY(EditAnywhere, Category = "Travel")
	FString LabelText = TEXT("CHASE TEST");

	UPROPERTY(EditAnywhere, Category = "Travel")
	FLinearColor DiscColor = FLinearColor(1.f, 0.45f, 0.05f);

	/** 表示を切り替えるか確かめる間隔(秒) */
	UPROPERTY(EditAnywhere, Category = "Travel", meta = (ClampMin = "0.05"))
	float CheckInterval = 0.25f;

private:
	void UpdateVisibility();
	void Show(bool bVisible);

	bool bShown = true;
	bool bTraveling = false;
	FTimerHandle CheckTimer;
};
