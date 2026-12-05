#pragma once

#include "CoreMinimal.h"
#include "Enemies/EnemyBase.h"
#include "DroneEnemy.generated.h"

class UStaticMeshComponent;

/**
 * ドローン(設計書 4章)。遠くに出て弧を描いて接近し、停止位置のまわりを上下・左右・前後に漂いながら弾を連射する。
 * 弱点はセンサー部
 */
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

	/** 接近するときに横へふくらむ量(cm)と、上へふくらむ量(cm)。左右はランダム */
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Movement")
	float ApproachSideCurve = 350.f;

	UPROPERTY(EditDefaultsOnly, Category = "Drone|Movement")
	float ApproachRise = 120.f;

	/** 停止位置のまわりを漂う幅(cm)。X が前後、Y が左右、Z が上下(プレイヤーへ向いた向きで) */
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Movement")
	FVector HoverAmplitude = FVector(120.f, 220.f, 90.f);

	/** 漂う速さ(1秒あたりの往復数)。軸ごとに変えて、同じ動きの繰り返しに見えないようにする */
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Movement")
	FVector HoverFrequency = FVector(0.13f, 0.21f, 0.29f);

	/** 動く向きに傾く最大の角度(度) */
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Movement", meta = (ClampMin = "0", ClampMax = "45"))
	float MaxBankDegrees = 22.f;

	/** 床からの最低の高さ(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Movement")
	float MinHeight = 60.f;

	/** 1回の攻撃で撃つ弾の数と間隔(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Attack", meta = (ClampMin = "1"))
	int32 BurstCount = 3;

	UPROPERTY(EditDefaultsOnly, Category = "Drone|Attack", meta = (ClampMin = "0.02"))
	float BurstInterval = 0.2f;

	/** 2発目以降の狙いのばらつき(度) */
	UPROPERTY(EditDefaultsOnly, Category = "Drone|Attack", meta = (ClampMin = "0"))
	float BurstSpreadDegrees = 3.f;

private:
	void FireOneShot();

	bool bMoving = false;
	FTimerHandle FirstAttackTimer;
	FTimerHandle BurstTimer;
	int32 BurstRemaining = 0;
	FVector ApproachStart = FVector::ZeroVector;
	FVector ApproachSide = FVector::ZeroVector;
	float ApproachDuration = 1.f;
	double MoveStartTime = 0.0;
	FVector HoverPhase = FVector::ZeroVector;
	FVector LastLocation = FVector::ZeroVector;
};
