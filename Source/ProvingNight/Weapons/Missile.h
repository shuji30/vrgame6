#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Missile.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;
class USoundBase;

/**
 * 銃の上の発射器から撃つミサイル(設計書 3章「ミサイル」)。銃が使い回す(オブジェクトプール)。
 * まっすぐ加速しながら飛び、何かに当たるか寿命が来ると爆発して、半径の中の敵にダメージを与える。敵にだけ効く
 */
UCLASS()
class PROVINGNIGHT_API AMissile : public AActor
{
	GENERATED_BODY()

public:
	AMissile();

	/** 撃つ。Causer は撃った銃(命中の記録用) */
	void Launch(const FVector& Start, const FVector& Direction, float InDamage, float InRadius, AActor* Causer);

	bool IsFlying() const { return bFlying; }

	/** 噴射の光の材質(撃つ銃が弾の軌跡の材質を渡す) */
	void SetFlameMaterial(UMaterialInterface* Material);

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Missile")
	TObjectPtr<UStaticMeshComponent> Body;

	/** 尖った先端 */
	UPROPERTY(VisibleAnywhere, Category = "Missile")
	TObjectPtr<UStaticMeshComponent> Nose;

	UPROPERTY(EditDefaultsOnly, Category = "Missile")
	FLinearColor NoseColor = FLinearColor(0.8f, 0.12f, 0.08f);

	/** 尾翼(板2枚を十字に交差) */
	UPROPERTY(VisibleAnywhere, Category = "Missile")
	TArray<TObjectPtr<UStaticMeshComponent>> Fins;

	/** 後ろの噴射の光 */
	UPROPERTY(VisibleAnywhere, Category = "Missile")
	TObjectPtr<UStaticMeshComponent> Flame;

	UPROPERTY(EditDefaultsOnly, Category = "Missile")
	TObjectPtr<UMaterialInterface> FlameMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Missile")
	FLinearColor FlameColor = FLinearColor(1.f, 0.35f, 0.05f);

	UPROPERTY(EditDefaultsOnly, Category = "Missile")
	FLinearColor BodyColor = FLinearColor(0.7f, 0.72f, 0.75f);

	/** 飛び出す速さと、最高速(cm/秒)、最高速になるまでの時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Missile", meta = (ClampMin = "0"))
	float LaunchSpeed = 1500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Missile", meta = (ClampMin = "100"))
	float MaxSpeed = 5500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Missile", meta = (ClampMin = "0.01"))
	float AccelerationTime = 0.35f;

	/** 寿命(秒)。過ぎたら空中で爆発する */
	UPROPERTY(EditDefaultsOnly, Category = "Missile", meta = (ClampMin = "0.1"))
	float LifeTime = 3.f;

	/** 爆発の色と大きさ(敵の撃破と同じ演出を使う) */
	UPROPERTY(EditDefaultsOnly, Category = "Missile")
	FLinearColor ExplosionColor = FLinearColor(0.9f, 0.45f, 0.1f);

	UPROPERTY(EditDefaultsOnly, Category = "Missile", meta = (ClampMin = "0.1"))
	float ExplosionScale = 1.4f;

	UPROPERTY(EditDefaultsOnly, Category = "Missile|Sound")
	TObjectPtr<USoundBase> ExplosionSound;

	UPROPERTY(EditDefaultsOnly, Category = "Missile|Sound")
	float ExplosionVolume = 0.6f;

private:
	void Explode(const FVector& Location);
	void Deactivate();

	bool bFlying = false;
	FVector Direction = FVector::ForwardVector;
	float Damage = 0.f;
	float Radius = 0.f;
	double LaunchTime = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<AActor> DamageCauser;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlameMid;
};
