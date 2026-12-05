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

	/** 引き金を引いている間、発射間隔ごとに撃ち続ける(サブマシンガン) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun")
	bool bAutomatic = false;

	/** 片手持ちの拡散角(度、半角) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "0"))
	float SpreadDegrees = 0.2f;

	/** 弾の太さ(cm、半径)。球で判定するので、わずかに狙いが外れても当たる。0 なら線で判定 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "0"))
	float BulletRadius = 1.5f;

	/** 1回の射撃で飛ばす本数(ショットガンは 8) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "1"))
	int32 PelletsPerShot = 1;

	/** 射程(cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun", meta = (ClampMin = "0"))
	float Range = 5000.f;

	/** 反動で銃口が跳ねる角度(度) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Recoil")
	float RecoilPitchDegrees = 9.f;

	/** 反動で銃が手前へ下がる距離(cm) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Recoil", meta = (ClampMin = "0"))
	float RecoilKickBackCm = 2.f;

	/** 反動が戻るまでの時間(秒) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Recoil", meta = (ClampMin = "0.01"))
	float RecoilRecoverTime = 0.16f;

	/** 両手持ちのときに拡散と反動にかける倍率 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Recoil", meta = (ClampMin = "0", ClampMax = "1"))
	float TwoHandedMultiplier = 0.5f;

	/** 射撃の振動 */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Feedback")
	float FireHapticAmplitude = 1.f;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Feedback")
	float FireHapticDuration = 0.1f;

	/** 空撃ちの振動(弱め) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Feedback")
	float DryFireHapticAmplitude = 0.2f;

	/** 振動の周波数。0 はランタイムの既定値(OpenXR では 0 が「指定なし」。1 だと 1Hz と解釈されて震えないことがある) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Feedback")
	float HapticFrequency = 0.f;

	/** マズルフラッシュの点灯時間(秒) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Feedback")
	float MuzzleFlashDuration = 0.05f;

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

	/** マガジンを入れたときの音(カシャッ) */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Sound")
	TObjectPtr<USoundBase> ReloadSound;

	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Gun|Sound")
	float ReloadVolume = 1.f;
};
