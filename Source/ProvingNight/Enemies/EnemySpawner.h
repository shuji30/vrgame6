#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Data/StageDataAsset.h"
#include "EnemySpawner.generated.h"

class AEnemyBase;
class AEnemyProjectile;
class AEnemyExplosion;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnSceneCleared);

/**
 * 敵の生成とプール管理(設計書 7章)。プレイヤーの立ち位置に置き、正面(X)を基準に出現位置を決める
 */
UCLASS()
class PROVINGNIGHT_API AEnemySpawner : public AActor
{
	GENERATED_BODY()

public:
	AEnemySpawner();

	/** シーンを始める。Player は狙う相手 */
	void StartScene(const FStageSceneDefinition& Scene, AActor* Player);

	/** 出ている敵と弾をすべて下げる */
	void StopScene();

	/** 敵弾を撃つ(プールから出す) */
	void FireProjectile(const FVector& Start, const FVector& Direction, float Speed, float Damage);

	/** 破壊演出を出す(プールから出す) */
	void PlayExplosion(const FVector& Location, const FLinearColor& Color, float Scale);

	/** 撃破の通知を受ける相手(GameState)と、その UFUNCTION 名。プールの敵すべてに付ける */
	void SetDefeatListener(UObject* Listener, FName FunctionName);

	UPROPERTY(BlueprintAssignable, Category = "Spawner")
	FOnSceneCleared OnSceneCleared;

	int32 GetActiveCount() const;

	/** 狙う相手だけを決める(シーンを始めずに SpawnExtraEnemy で出すとき。チュートリアル) */
	void SetPlayer(AActor* Player) { PlayerActor = Player; }

	/** シーンの出現リストとは別に敵を1体出す(ボスが護衛を呼ぶとき)。位置の決め方は出現リストと同じ */
	AEnemyBase* SpawnExtraEnemy(TSubclassOf<AEnemyBase> EnemyClass, float AngleDegrees, float SpawnDistance, float HoldDistance, float Height);

	/** Except 以外の出ている敵を、得点なしで爆発させて下げる(ボスを倒したとき)。シーンは続け、場が空いたらクリアになる */
	void DestroyOtherEnemies(AEnemyBase* Except);

protected:
	virtual void BeginPlay() override;

	/** 出現を確かめる間隔(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Spawner", meta = (ClampMin = "0.02"))
	float SpawnCheckInterval = 0.1f;

	/** 敵弾のクラスと、最初に作っておく数 */
	UPROPERTY(EditDefaultsOnly, Category = "Spawner")
	TSubclassOf<AEnemyProjectile> ProjectileClass;

	UPROPERTY(EditDefaultsOnly, Category = "Spawner", meta = (ClampMin = "0"))
	int32 InitialProjectilePool = 16;

	/** 破壊演出のクラスと、最初に作っておく数 */
	UPROPERTY(EditDefaultsOnly, Category = "Spawner")
	TSubclassOf<AEnemyExplosion> ExplosionClass;

	UPROPERTY(EditDefaultsOnly, Category = "Spawner", meta = (ClampMin = "0"))
	int32 InitialExplosionPool = 6;

	/** 敵1種類につき最初に作っておく数 */
	UPROPERTY(EditDefaultsOnly, Category = "Spawner", meta = (ClampMin = "0"))
	int32 InitialEnemyPoolPerClass = 4;

private:
	void TickSpawn();
	AEnemyBase* AcquireEnemy(TSubclassOf<AEnemyBase> EnemyClass);
	AEnemyBase* SpawnPooledEnemy(TSubclassOf<AEnemyBase> EnemyClass);
	AEnemyProjectile* AcquireProjectile();
	AEnemyExplosion* AcquireExplosion();
	void PrewarmPool(TSubclassOf<AEnemyBase> EnemyClass);
	FVector ToWorld(float AngleDegrees, float Distance, float Height) const;

	UFUNCTION()
	void HandleEnemyDeactivated(AEnemyBase* Enemy);

	UPROPERTY()
	TArray<TObjectPtr<AEnemyBase>> EnemyPool;

	UPROPERTY()
	TArray<TObjectPtr<AEnemyProjectile>> ProjectilePool;

	UPROPERTY()
	TArray<TObjectPtr<AEnemyExplosion>> ExplosionPool;

	FStageSceneDefinition CurrentScene;
	TWeakObjectPtr<AActor> PlayerActor;
	TWeakObjectPtr<UObject> DefeatListener;
	FName DefeatFunctionName;
	int32 NextEntryIndex = 0;
	double LastSpawnTime = 0.0;
	bool bSceneRunning = false;
	FTimerHandle SpawnTimer;
};
