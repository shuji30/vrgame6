#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GunBase.generated.h"

class UGunDataAsset;
class AMagazine;
class UStaticMeshComponent;
class UPointLightComponent;
class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGunGrabbed, AGunBase*, Gun);

/**
 * 銃の基底クラス(設計書 7章)。射撃・反動・残弾表示・マガジンの出し入れを持つ。
 * 見た目は箱を組み合わせた仮の形。本番のモデルは Blueprint の子クラスで差し替える
 */
UCLASS()
class PROVINGNIGHT_API AGunBase : public AActor
{
	GENERATED_BODY()

public:
	AGunBase();

	/** 手に持つ。Hand はモーションコントローラー(HMD がないときは画面用の手)。bUseHandGrip が false なら向きを補正しない */
	void Grab(USceneComponent* Hand, EControllerHand InHand, bool bUseHandGrip = true);

	/** 手から放して置き場所に戻す */
	void Release();

	bool IsHeld() const { return HeldBy != nullptr; }

	/** トリガー(設計書 7章の 1〜6 番) */
	void Fire();

	/** マガジンを排出する(トラックパッド押し込み) */
	void EjectMagazine();

	/** マガジンを差し込む。差し込めたら true */
	bool InsertMagazine(AMagazine* Magazine);

	bool HasMagazine() const { return CurrentMagazine != nullptr; }

	/** 予備マガジンを差し込める位置(ワールド座標) */
	FVector GetMagWellLocation() const;

	/** 反対の手を添える位置(ワールド座標) */
	FVector GetSupportGripLocation() const;

	/** 両手持ちの切り替え */
	void SetTwoHanded(bool bInTwoHanded);

	int32 GetMagazineSize() const;
	int32 GetAmmo() const;

	TSubclassOf<AMagazine> GetMagazineClass() const { return MagazineClass; }

	/** 置き場所を今の位置にする */
	void SetHomeTransform(const FTransform& InHome) { HomeTransform = InHome; }

	UPROPERTY(BlueprintAssignable, Category = "Gun")
	FOnGunGrabbed OnGrabbed;

protected:
	virtual void BeginPlay() override;

	/** 手に持つ位置。モーションコントローラーの原点がここに来る */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<USceneComponent> GripPoint;

	/** 反動で回る部分。見た目はすべてこの下に付ける */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<USceneComponent> RecoilPivot;

	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UStaticMeshComponent> GripMesh;

	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UStaticMeshComponent> SlideMesh;

	/** 照準の目印(前と後ろ) */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UStaticMeshComponent> FrontSightMesh;

	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UStaticMeshComponent> RearSightMesh;

	/** 銃口。X 方向に撃つ(仮モデルのソケット `Muzzle` に当たる) */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<USceneComponent> Muzzle;

	/** マガジンの差し込み口 */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<USceneComponent> MagWell;

	/** 両手持ちで反対の手を添える位置 */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<USceneComponent> SupportGrip;

	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UStaticMeshComponent> MuzzleFlashMesh;

	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UPointLightComponent> MuzzleFlashLight;

	/** 銃の側面の残弾表示(設計書 5章) */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UTextRenderComponent> AmmoText;

	/** 銃の値。未設定ならハンドガンの初期値を使う */
	UPROPERTY(EditDefaultsOnly, Category = "Gun")
	TObjectPtr<UGunDataAsset> GunData;

	UPROPERTY(EditDefaultsOnly, Category = "Gun")
	TSubclassOf<AMagazine> MagazineClass;

	/**
	 * 手(コントローラーの Grip ポーズ)が銃のどこを、どの向きで握るか(銃の座標で)。掴むと、この位置と向きが手に重なる。
	 * 初期値は XR テンプレートのピストルの掴み位置(握りに対して 85° 起こす)を、この銃の向き(X が銃口)に換算したもの。実機で合わせる
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Gun")
	FRotator HandGripRotation = FRotator(85.f, 0.f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun")
	FVector HandGripLocation = FVector(-1.f, 0.f, -3.f);

	/** マズルフラッシュの明るさ */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Feedback")
	float MuzzleFlashIntensity = 3000.f;

	/** 射線のデバッグ表示(タスク6の確認用) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Debug")
	bool bDrawDebugTrace = false;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Debug")
	float DebugTraceDuration = 0.1f;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	FLinearColor BodyColor = FLinearColor(0.08f, 0.08f, 0.1f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	FLinearColor AccentColor = FLinearColor(0.f, 0.8f, 1.f);

	/** 反動の戻りを計算する間隔(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Recoil", meta = (ClampMin = "0.005"))
	float RecoilUpdateInterval = 0.011f;

private:
	const UGunDataAsset* GetData() const;
	void UpdateAmmoText();
	void PlayHaptic(float Amplitude, float Duration);
	void StopHaptic();
	void StartRecoil();
	void UpdateRecoil();
	void HideMuzzleFlash();
	void TraceShot(const FVector& Start, const FVector& Direction, float SpreadDegrees, float Damage, bool& bOutAnyHit);

	UPROPERTY()
	TObjectPtr<AMagazine> CurrentMagazine;

	UPROPERTY()
	TObjectPtr<USceneComponent> HeldBy;

	EControllerHand HeldHand = EControllerHand::Right;
	FTransform HomeTransform;
	bool bTwoHanded = false;
	double LastFireTime = -1000.0;
	double RecoilStartTime = 0.0;
	float CurrentRecoilPitch = 0.f;
	FTimerHandle RecoilTimer;
	FTimerHandle FlashTimer;
	FTimerHandle HapticTimer;
};
