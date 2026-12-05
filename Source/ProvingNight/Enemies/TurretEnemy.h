#pragma once

#include "CoreMinimal.h"
#include "Enemies/EnemyBase.h"
#include "TurretEnemy.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;

/**
 * タレット(設計書 4章・11章)。床からせり上がって定位置に据わり、プレイヤーへ砲身を向ける。
 * ロックオンサイトが縮み切る1秒前に狙いを固定して予告線を出し、その線の上へ撃つ(体を動かせば避けられる)。
 * 弱点は砲身の根元
 */
UCLASS()
class PROVINGNIGHT_API ATurretEnemy : public AEnemyBase
{
	GENERATED_BODY()

public:
	ATurretEnemy();

	virtual void ActivateEnemy(const FEnemyActivation& Activation) override;
	virtual void DeactivateEnemy() override;

protected:
	virtual void BeginPlay() override;
	virtual bool IsWeakpointHit(const FShotHitInfo& Hit) const override;
	virtual bool UpdateMovement(float DeltaSeconds) override;
	virtual void PerformAttack() override;

	UPROPERTY(VisibleAnywhere, Category = "Turret")
	TObjectPtr<UStaticMeshComponent> Base;

	/** 向きを変える頭(砲身と根元が付く) */
	UPROPERTY(VisibleAnywhere, Category = "Turret")
	TObjectPtr<USceneComponent> HeadPivot;

	UPROPERTY(VisibleAnywhere, Category = "Turret")
	TObjectPtr<UStaticMeshComponent> Head;

	UPROPERTY(VisibleAnywhere, Category = "Turret")
	TObjectPtr<UStaticMeshComponent> Barrel;

	/** 弱点 */
	UPROPERTY(VisibleAnywhere, Category = "Turret")
	TObjectPtr<UStaticMeshComponent> BarrelRoot;

	/** 予告線(ワールド座標に置く) */
	UPROPERTY(VisibleAnywhere, Category = "Turret")
	TObjectPtr<UStaticMeshComponent> AimLine;

	/** 予告線の材質(発光する M_Tracer を Blueprint で入れる) */
	UPROPERTY(EditDefaultsOnly, Category = "Turret")
	TObjectPtr<UMaterialInterface> GlowMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Turret")
	FLinearColor BodyColor = FLinearColor(0.14f, 0.15f, 0.17f);

	UPROPERTY(EditDefaultsOnly, Category = "Turret")
	FLinearColor HeadColor = FLinearColor(0.3f, 0.31f, 0.35f);

	UPROPERTY(EditDefaultsOnly, Category = "Turret")
	FLinearColor WeakpointColor = FLinearColor(1.f, 0.f, 0.6f);

	UPROPERTY(EditDefaultsOnly, Category = "Turret")
	FLinearColor AimLineColor = FLinearColor(1.5f, 0.05f, 0.02f);

	/** 撃つ何秒前に狙いを固定して予告線を出すか */
	UPROPERTY(EditDefaultsOnly, Category = "Turret", meta = (ClampMin = "0.1"))
	float AimLineTime = 1.f;

	/** 予告線の太さ(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Turret", meta = (ClampMin = "0.1"))
	float AimLineThickness = 1.5f;

	/** せり上がる深さ(cm)と時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Turret", meta = (ClampMin = "0"))
	float RiseDepth = 120.f;

	UPROPERTY(EditDefaultsOnly, Category = "Turret", meta = (ClampMin = "0.05"))
	float RiseTime = 0.8f;

	/** 頭がプレイヤーへ向き直る速さ(度/秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Turret", meta = (ClampMin = "1"))
	float TurnSpeedDegrees = 120.f;

private:
	FVector GetMuzzleLocation() const;

	bool bRisen = false;
	bool bAimLocked = false;
	FVector LockedTarget = FVector::ZeroVector;
	double RiseStartTime = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> AimLineMid;
};
