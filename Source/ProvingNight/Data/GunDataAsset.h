#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "GunDataAsset.generated.h"

class USoundBase;

/** 銃1種類分の値(設計書 4章・7章)。初期値はハンドガン */
UCLASS(BlueprintType)
class PROVINGNIGHT_API UGunDataAsset : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:
	UGunDataAsset();

	/** 1発のダメージ */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "0"))
	float Damage = 25.f;

	/** 装弾数 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "1"))
	int32 MagazineSize = 12;

	/** 発射間隔(秒)。経過時間で判定する */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "0"))
	float FireInterval = 0.15f;

	/** 片手持ちの拡散角(度、半角) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "0"))
	float SpreadDegrees = 0.6f;

	/** 1回の射撃で飛ばす本数(ショットガンは 8) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "1"))
	int32 PelletsPerShot = 1;

	/** 射程(cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "0"))
	float Range = 5000.f;

	/** 反動で銃口が跳ねる角度(度) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Recoil")
	float RecoilPitchDegrees = 6.f;

	/** 反動が戻るまでの時間(秒) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Recoil", meta = (ClampMin = "0.01"))
	float RecoilRecoverTime = 0.12f;

	/** 両手持ちのときに拡散と反動にかける倍率 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Recoil", meta = (ClampMin = "0", ClampMax = "1"))
	float TwoHandedMultiplier = 0.5f;

	/** 射撃の振動 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Feedback")
	float FireHapticAmplitude = 0.8f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Feedback")
	float FireHapticDuration = 0.06f;

	/** 空撃ちの振動(弱め) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Feedback")
	float DryFireHapticAmplitude = 0.2f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Feedback")
	float HapticFrequency = 1.f;

	/** マズルフラッシュの点灯時間(秒) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Feedback")
	float MuzzleFlashDuration = 0.04f;

	/** 銃声 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Sound")
	TObjectPtr<USoundBase> FireSound;

	/** 空撃ち音。仮素材は銃声の音程を上げて小さく鳴らす */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Sound")
	TObjectPtr<USoundBase> DryFireSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Sound")
	float DryFireVolume = 0.35f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Sound")
	float DryFirePitch = 2.5f;
};
