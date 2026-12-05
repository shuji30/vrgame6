#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "EnemyExplosion.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;
class UMaterialInterface;
class UMaterialInstanceDynamic;

/**
 * 敵を倒したときの破壊演出(設計書 5章「撃破:敵ごとの破壊演出」)。火の玉が広がり、破片が飛び散る。
 * スポナーが数個持って使い回す(オブジェクトプール)。毎フレームの Tick は使わず、短い間隔のタイマーで動かす。
 * 快適性(設計書 3章・8章)のため、白い大きな閃光は使わず、橙色の火の玉を短く出すだけにする
 */
UCLASS()
class PROVINGNIGHT_API AEnemyExplosion : public AActor
{
	GENERATED_BODY()

public:
	AEnemyExplosion();

	/** Location で爆発させる。Color は破片の色、Scale は大きさの倍率 */
	void Play(const FVector& Location, const FLinearColor& Color, float Scale);

	bool IsPlaying() const { return bPlaying; }

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Explosion")
	TObjectPtr<UStaticMeshComponent> Fireball;

	UPROPERTY(VisibleAnywhere, Category = "Explosion")
	TObjectPtr<UPointLightComponent> Light;

	/** 火の玉の材質。発光する材質(Color パラメータ付き)を Blueprint で設定する */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion")
	TObjectPtr<UMaterialInterface> FireballMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Explosion")
	FLinearColor FireballColor = FLinearColor(0.16f, 0.03f, 0.004f);   // 発光の材質で数倍に明るくなるので暗めに置く。白く飛ばさない

	/** 火の玉の最大の直径(cm、倍率 1 のとき) */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion", meta = (ClampMin = "1"))
	float FireballSize = 90.f;

	/** 火の玉が広がって消えるまで(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion", meta = (ClampMin = "0.02"))
	float FireballDuration = 0.22f;

	UPROPERTY(EditDefaultsOnly, Category = "Explosion", meta = (ClampMin = "0"))
	float LightIntensity = 30000.f;

	UPROPERTY(EditDefaultsOnly, Category = "Explosion", meta = (ClampMin = "0.02"))
	float LightDuration = 0.3f;

	/** 破片の数(作るときに決まる。変えたら Blueprint を開き直す) */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion|Debris", meta = (ClampMin = "0", ClampMax = "64"))
	int32 DebrisCount = 16;

	/** 破片の大きさ(cm)の幅 */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion|Debris")
	FVector2D DebrisSizeRange = FVector2D(3.f, 9.f);

	/** 破片の飛ぶ速さ(cm/秒)の幅 */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion|Debris")
	FVector2D DebrisSpeedRange = FVector2D(350.f, 900.f);

	/** 破片を上へ持ち上げる速さ(cm/秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion|Debris")
	float DebrisUpSpeed = 250.f;

	/** 破片の回転の速さ(度/秒)の最大 */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion|Debris", meta = (ClampMin = "0"))
	float DebrisSpinDegrees = 900.f;

	/** 破片が消えるまで(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion|Debris", meta = (ClampMin = "0.1"))
	float DebrisLifeTime = 2.f;

	/** 見た目の更新間隔(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Explosion", meta = (ClampMin = "0.005"))
	float UpdateInterval = 0.011f;

private:
	void UpdateFlash();
	void Finish();

	UPROPERTY()
	TArray<TObjectPtr<UStaticMeshComponent>> Debris;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> DebrisMaterials;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FireballMid;

	bool bPlaying = false;
	float CurrentScale = 1.f;
	double StartTime = 0.0;
	FTimerHandle FlashTimer;
	FTimerHandle FinishTimer;
};
