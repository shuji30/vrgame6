#pragma once

#include "CoreMinimal.h"
#include "Enemies/EnemyBase.h"
#include "TargetEnemy.generated.h"

class UStaticMeshComponent;

/** 固定ターゲット(設計書 4章)。出現して一定時間で引っ込む。弱点は中心 */
UCLASS()
class PROVINGNIGHT_API ATargetEnemy : public AEnemyBase
{
	GENERATED_BODY()

public:
	ATargetEnemy();

protected:
	virtual void BeginPlay() override;
	virtual bool IsWeakpointHit(const FShotHitInfo& Hit) const override;

	UPROPERTY(VisibleAnywhere, Category = "Target")
	TObjectPtr<UStaticMeshComponent> OuterDisc;

	UPROPERTY(VisibleAnywhere, Category = "Target")
	TObjectPtr<UStaticMeshComponent> MiddleDisc;

	UPROPERTY(VisibleAnywhere, Category = "Target")
	TObjectPtr<UStaticMeshComponent> CenterDisc;

	/** 弱点(中心)の半径(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Target", meta = (ClampMin = "0"))
	float WeakpointRadius = 6.f;

	UPROPERTY(EditDefaultsOnly, Category = "Target")
	FLinearColor OuterColor = FLinearColor(0.9f, 0.05f, 0.1f);

	UPROPERTY(EditDefaultsOnly, Category = "Target")
	FLinearColor MiddleColor = FLinearColor(0.75f, 0.75f, 0.7f);

	UPROPERTY(EditDefaultsOnly, Category = "Target")
	FLinearColor CenterColor = FLinearColor(1.f, 0.6f, 0.f);
};
