#pragma once

#include "CoreMinimal.h"
#include "Enemies/EnemyBase.h"
#include "WeaponCrateEnemy.generated.h"

class UStaticMeshComponent;
class AGunBase;

/**
 * 武器箱(設計書 4章)。出現して8秒で消える。壊すと手元の台に特殊武器(サブマシンガンかショットガン)が出る。得点は0
 */
UCLASS()
class PROVINGNIGHT_API AWeaponCrateEnemy : public AEnemyBase
{
	GENERATED_BODY()

public:
	AWeaponCrateEnemy();

	virtual bool ReceiveShot_Implementation(const FShotHitInfo& Hit) override;

protected:
	virtual void BeginPlay() override;
	virtual bool UpdateMovement(float DeltaSeconds) override;

	UPROPERTY(VisibleAnywhere, Category = "Crate")
	TObjectPtr<UStaticMeshComponent> Box;

	/** 黒い帯(2本) */
	UPROPERTY(VisibleAnywhere, Category = "Crate")
	TObjectPtr<UStaticMeshComponent> BandA;

	UPROPERTY(VisibleAnywhere, Category = "Crate")
	TObjectPtr<UStaticMeshComponent> BandB;

	/** 壊したときに台に出す特殊武器。この中から1つを選ぶ */
	UPROPERTY(EditDefaultsOnly, Category = "Crate")
	TArray<TSubclassOf<AGunBase>> RewardClasses;

	UPROPERTY(EditDefaultsOnly, Category = "Crate")
	FLinearColor BoxColor = FLinearColor(1.f, 0.62f, 0.02f);

	UPROPERTY(EditDefaultsOnly, Category = "Crate")
	FLinearColor BandColor = FLinearColor(0.02f, 0.02f, 0.02f);

	/** 目立たせるため、ゆっくり回す(度/秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Crate")
	float SpinDegrees = 60.f;

private:
	void GiveReward();
};
