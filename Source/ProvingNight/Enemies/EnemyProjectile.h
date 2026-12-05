#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;

/** 敵弾(設計書 4章)。目で見て避けられる速度の実体弾。プールで再利用する */
UCLASS()
class PROVINGNIGHT_API AEnemyProjectile : public AActor
{
	GENERATED_BODY()

public:
	AEnemyProjectile();

	void Launch(const FVector& Start, const FVector& Direction, float Speed, float InDamage);
	void Deactivate();
	bool IsActive() const { return bActive; }

protected:
	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp,
		int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UStaticMeshComponent> Mesh;

	UPROPERTY(VisibleAnywhere, Category = "Projectile")
	TObjectPtr<UProjectileMovementComponent> Movement;

	/** 飛び続ける最長時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Projectile", meta = (ClampMin = "0.1"))
	float MaxLifeTime = 6.f;

	UPROPERTY(EditDefaultsOnly, Category = "Projectile")
	FLinearColor Color = FLinearColor(1.f, 0.2f, 0.05f);

private:
	float Damage = 0.f;
	bool bActive = false;
	FTimerHandle LifeTimer;
};
