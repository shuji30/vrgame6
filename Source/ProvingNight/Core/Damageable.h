#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "Damageable.generated.h"

/** 1発の命中で渡す情報(設計書 7章「射撃処理の流れ」4番) */
USTRUCT(BlueprintType)
struct FShotHitInfo
{
	GENERATED_BODY()

	/** 弱点倍率をかける前のダメージ */
	UPROPERTY(BlueprintReadWrite, Category = "Shot")
	float Damage = 0.f;

	/** 命中した位置(ワールド座標) */
	UPROPERTY(BlueprintReadWrite, Category = "Shot")
	FVector HitLocation = FVector::ZeroVector;

	/** 弾の進む向き */
	UPROPERTY(BlueprintReadWrite, Category = "Shot")
	FVector ShotDirection = FVector::ForwardVector;

	/** 命中した部品。弱点の判定に使う */
	UPROPERTY(BlueprintReadWrite, Category = "Shot")
	TObjectPtr<UPrimitiveComponent> HitComponent = nullptr;

	/** 撃った側(銃) */
	UPROPERTY(BlueprintReadWrite, Category = "Shot")
	TObjectPtr<AActor> DamageCauser = nullptr;
};

UINTERFACE(MinimalAPI, BlueprintType)
class UDamageable : public UInterface
{
	GENERATED_BODY()
};

/**
 * 撃たれる物の共通口。銃は敵を直接参照せず、このインターフェース越しにダメージを渡す(設計書 7章)
 */
class PROVINGNIGHT_API IDamageable
{
	GENERATED_BODY()

public:
	/** 命中を受け取る。命中として数える(命中率に入れる)なら true を返す */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Damage")
	bool ReceiveShot(const FShotHitInfo& Hit);
};
