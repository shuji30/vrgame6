#pragma once

#include "CoreMinimal.h"
#include "Enemies/EnemyBase.h"
#include "DroneEnemy.generated.h"

class UStaticMeshComponent;

/** ドローン(設計書 4章)。遠くに出て接近し、止まってから低速の弾を撃つ。弱点はセンサー部 */
UCLASS()
class PROVINGNIGHT_API ADroneEnemy : public AEnemyBase
{
	GENERATED_BODY()

public:
	ADroneEnemy();

	virtual void ActivateEnemy(const FEnemyActivation& Activation) override;

protected:
	virtual void BeginPlay() override;
	virtual bool IsWeakpointHit(const FShotHitInfo& Hit) const override;
	virtual bool UpdateMovement(float DeltaSeconds) override;
	virtual void PerformAttack() override;

	UPROPERTY(VisibleAnywhere, Category = "Drone")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Drone")
	TObjectPtr<UStaticMeshComponent> LeftRotor;

	UPROPERTY(VisibleAnywhere, Category = "Drone")
	TObjectPtr<UStaticMeshComponent> RightRotor;

	/** 弱点 */
	UPROPERTY(VisibleAnywhere, Category = "Drone")
	TObjectPtr<UStaticMeshComponent> Sensor;

	UPROPERTY(EditDefaultsOnly, Category = "Drone")
	FLinearColor BodyColor = FLinearColor(0.12f, 0.12f, 0.16f);

	UPROPERTY(EditDefaultsOnly, Category = "Drone")
	FLinearColor RotorColor = FLinearColor(0.3f, 0.3f, 0.35f);

	UPROPERTY(EditDefaultsOnly, Category = "Drone")
	FLinearColor SensorColor = FLinearColor(1.f, 0.f, 0.6f);

	/** 停止位置に着いたとみなす距離(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Drone")
	float ArriveTolerance = 5.f;

	/** 着いてから最初の攻撃までの時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Drone")
	float FirstAttackDelay = 1.f;

private:
	bool bMoving = false;
	FTimerHandle FirstAttackTimer;
};
