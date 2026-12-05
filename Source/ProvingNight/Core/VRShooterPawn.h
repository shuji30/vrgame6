#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Pawn.h"
#include "InputCoreTypes.h"
#include "VRShooterPawn.generated.h"

class UCameraComponent;
class USphereComponent;
class UStaticMeshComponent;
class USkeletalMeshComponent;
class UTextRenderComponent;
class UMotionControllerComponent;
class UInputAction;
class UInputMappingContext;
class AGunBase;
class AMagazine;
class UMaterialInterface;
class UMaterialInstanceDynamic;
struct FInputActionValue;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnPlayerDefeated);

/**
 * プレイヤー(設計書 3章・7章)。HMD・両手・体力を持ち、掴む・撃つ・リロードの入力を銃に渡す。
 * 移動とスナップターンはない(定位置で撃つ)。HMD がないときは画面とマウスで試せる
 */
UCLASS()
class PROVINGNIGHT_API AVRShooterPawn : public APawn
{
	GENERATED_BODY()

public:
	AVRShooterPawn();

	/** 敵弾の被弾 */
	void ApplyPlayerDamage(float Damage);

	/** 体力を回復する(シーンクリア時) */
	void Heal(float Amount);

	/** 被弾を受け付けるか(戦闘中だけ true) */
	void SetCanTakeDamage(bool bInCanTakeDamage) { bCanTakeDamage = bInCanTakeDamage; }

	float GetHealth() const { return Health; }
	float GetMaxHealth() const { return MaxHealth; }
	void ResetHealth();

	/** 手に持っている銃をすべて放す */
	void ReleaseGun();

	/** 持っている銃すべてについて、空のマガジンを落とし、満タンのマガジンを入れる */
	void ReloadHeldGun();

	/** 1丁だけリロードする */
	void ReloadGun(AGunBase* Gun);

	/** 持っている特殊武器をすべて失い、持ち替える前の拳銃に戻す(被弾したとき、設計書 4章) */
	void LoseSpecialWeapons();

	bool IsGunTiltedSideways(const AGunBase* Gun) const;

	/** その手に持っている銃(チュートリアルが残弾を見る) */
	AGunBase* GetHeldGun(bool bLeftHand) const { return GunIn(bLeftHand); }

	/** 設定(利き手、座位の高さ補正、リロード方式)を読み直して反映する(設計書 12章) */
	void ApplySettings();

	UPROPERTY(BlueprintAssignable, Category = "Player")
	FOnPlayerDefeated OnPlayerDefeated;

protected:
	virtual void BeginPlay() override;
	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	// --- 部品 ---
	UPROPERTY(VisibleAnywhere, Category = "VR")
	TObjectPtr<USceneComponent> VROrigin;

	UPROPERTY(VisibleAnywhere, Category = "VR")
	TObjectPtr<UCameraComponent> Camera;

	/** 敵弾が当たる頭の判定 */
	UPROPERTY(VisibleAnywhere, Category = "VR")
	TObjectPtr<USphereComponent> HeadCollision;

	UPROPERTY(VisibleAnywhere, Category = "VR")
	TObjectPtr<UMotionControllerComponent> LeftController;

	UPROPERTY(VisibleAnywhere, Category = "VR")
	TObjectPtr<UMotionControllerComponent> RightController;

	/** HMD がないときの手(カメラに付ける) */
	UPROPERTY(VisibleAnywhere, Category = "Desktop")
	TObjectPtr<USceneComponent> DesktopLeftHand;

	UPROPERTY(VisibleAnywhere, Category = "Desktop")
	TObjectPtr<USceneComponent> DesktopRightHand;

	/** 手のモデル(XR テンプレートの手を仮に使う) */
	UPROPERTY(VisibleAnywhere, Category = "VR")
	TObjectPtr<USkeletalMeshComponent> LeftHandMesh;

	UPROPERTY(VisibleAnywhere, Category = "VR")
	TObjectPtr<USkeletalMeshComponent> RightHandMesh;

	/** 利き手でない側の手首の体力表示(設計書 5章) */
	UPROPERTY(VisibleAnywhere, Category = "UI")
	TObjectPtr<UTextRenderComponent> HealthText;

	/** ポーズ中の表示 */
	UPROPERTY(VisibleAnywhere, Category = "UI")
	TObjectPtr<UTextRenderComponent> PauseText;

	// --- 設定 ---
	/** 左利きなら true(設計書 3章「利き手の切り替え」) */
	UPROPERTY(EditDefaultsOnly, Category = "Player")
	bool bLeftHanded = false;

	UPROPERTY(EditDefaultsOnly, Category = "Player", meta = (ClampMin = "1"))
	float MaxHealth = 100.f;

	/** 手から銃を掴める距離(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Player|Grab", meta = (ClampMin = "1"))
	float GrabRadius = 20.f;

	/** かんたんリロード(設計書 3章): 弾切れの銃をこの角度(度)以上横に倒してグリップを押すと装填する */
	UPROPERTY(EditDefaultsOnly, Category = "VR|Input", meta = (ClampMin = "10", ClampMax = "90"))
	float TiltReloadAngleDegrees = 60.f;

	/** 反対の手を銃に添えたとみなす距離(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Player|Grab", meta = (ClampMin = "1"))
	float SupportGripRadius = 14.f;

	/** 頭からこれ以上下に手を下ろすと「腰」とみなす(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Player|Reload", meta = (ClampMin = "0"))
	float HipDropFromHead = 55.f;

	/** 腰とみなす頭からの水平距離の上限(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Player|Reload", meta = (ClampMin = "0"))
	float HipHorizontalRadius = 60.f;

	/** マガジンを差し込み口にこの距離まで近づけると入る(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Player|Reload", meta = (ClampMin = "1"))
	float MagazineInsertRadius = 10.f;

	/** 持っているマガジンと差し込み口の距離を見る間隔(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Player|Reload", meta = (ClampMin = "0.005"))
	float MagazineCheckInterval = 0.02f;

	/** 被弾時に視界の縁を暗くする強さ(ビネット)。DamageVignetteMaterial がないときに使う */
	UPROPERTY(EditDefaultsOnly, Category = "Player|Damage")
	float DamageVignetteIntensity = 1.6f;

	/** 被弾時に視界の縁を赤くするポストプロセスのマテリアル(Intensity 0〜1 で強さを変える。設計書 3章・8章) */
	UPROPERTY(EditDefaultsOnly, Category = "Player|Damage")
	TObjectPtr<UMaterialInterface> DamageVignetteMaterial;

	/** 座位のとき、目の高さを持ち上げる量(cm。設計書 12章「座位(高さを補正)」) */
	UPROPERTY(EditDefaultsOnly, Category = "Player")
	float SeatedHeightOffset = 45.f;

	/** 簡易リロードで、銃が腰にあるかを見る間隔(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Player|Reload", meta = (ClampMin = "0.02"))
	float SimpleReloadCheckInterval = 0.1f;

	/** 被弾表現が消えるまで(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Player|Damage", meta = (ClampMin = "0.05"))
	float DamageVignetteTime = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Player|Damage", meta = (ClampMin = "0.005"))
	float DamageVignetteUpdateInterval = 0.02f;

	UPROPERTY(EditDefaultsOnly, Category = "Player|Damage")
	float DamageHapticAmplitude = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Player|Damage")
	float DamageHapticDuration = 0.2f;

	/** HMD がないときの目の高さと、手の位置(カメラ基準、cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Desktop")
	float DesktopEyeHeight = 165.f;

	UPROPERTY(EditDefaultsOnly, Category = "Desktop")
	FVector DesktopRightHandOffset = FVector(35.f, 12.f, -18.f);

	UPROPERTY(EditDefaultsOnly, Category = "Desktop")
	FVector DesktopLeftHandOffset = FVector(30.f, -15.f, -25.f);

	/** HMD がないとき、この距離(cm)以内の銃を掴める */
	UPROPERTY(EditDefaultsOnly, Category = "Desktop")
	float DesktopGrabRange = 400.f;

	// --- 入力(設計書 3章。Vive コントローラーと、画面で試すためのキーボード・マウス) ---
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> LeftGripKeys;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> RightGripKeys;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> LeftTriggerKeys;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> RightTriggerKeys;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> LeftTrackpadKeys;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> RightTrackpadKeys;

	/** 画面で試すときのポーズ(VR では各手のメニューボタンの長押し) */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> MenuKeys;

	/** 各手のメニューボタン。短く押すとその手の銃からミサイル、長押しでポーズ(設計書 3章) */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> LeftMenuKeys;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> RightMenuKeys;

	/** 画面で試すときのミサイル(持っている銃すべてから) */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> DesktopMissileKeys;

	/** メニューボタンをこの秒数押し続けるとポーズ */
	UPROPERTY(EditDefaultsOnly, Category = "Input", meta = (ClampMin = "0.1"))
	float MenuHoldTime = 1.f;

	/** 画面で試すときの一発リロード */
	UPROPERTY(EditDefaultsOnly, Category = "Input")
	TArray<FKey> DesktopReloadKeys;

	UPROPERTY(EditDefaultsOnly, Category = "Input")
	float DesktopLookSensitivity = 1.f;

	/**
	 * 入力割り当てのアセット。VR(OpenXR)ではプロジェクト設定の Default Mapping Contexts に登録したアセットでないと
	 * コントローラーの入力が届かないため、VR で遊ぶときは必ず設定する。未設定ならキーの配列から起動時に作る(画面での確認用)
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputMappingContext> InputMapping;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> GripLeftAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> GripRightAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> TriggerLeftAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> TriggerRightAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> TrackpadLeftAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> TrackpadRightAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> MenuAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> MenuLeftAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> MenuRightAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> DesktopMissileAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> DesktopReloadAction;

	UPROPERTY(EditDefaultsOnly, Category = "Input|Assets")
	TObjectPtr<UInputAction> DesktopLookAction;

	/** 確認用の自動射撃の間隔(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Debug", meta = (ClampMin = "0.05"))
	float AutoTestInterval = 0.4f;

private:
	UInputAction* MakeAction(const TCHAR* Name, const TArray<FKey>& Keys, bool bAxis2D = false);

	USceneComponent* GetHand(bool bDominant) const;
	EControllerHand GetControllerHand(bool bDominant) const;
	bool IsHandAtHip(USceneComponent* Hand) const;
	AGunBase* FindGrabbableGun(USceneComponent* Hand) const;
	void UpdateHealthText();
	void UpdateDamageVignette();
	void CheckMagazineInsert();
	void StopHaptics();
	bool AreHapticsEnabled() const;
	/** 簡易リロード: 弾の減った銃を腰に下げたら装填する */
	void CheckSimpleReload();
	FTimerHandle SimpleReloadTimer;
	FVector BaseActorLocation = FVector::ZeroVector;
	FDelegateHandle SettingsHandle;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> DamageVignetteMid;

#if !UE_BUILD_SHIPPING
	/** 確認用: -PNAutoTest を付けて HMD なしで起動すると、銃を掴んで出ている敵を順に撃つ */
	void AutoTestStep();
	FTimerHandle AutoTestTimer;
	FTimerHandle AutoTestShotTimer;
	bool bAutoTestTriedSecond = false;
#endif

	// 入力ハンドラ
	void OnGripLeft(const FInputActionValue& Value);
	void OnGripRight(const FInputActionValue& Value);
	void OnTriggerLeftPressed(const FInputActionValue& Value);
	void OnTriggerRightPressed(const FInputActionValue& Value);
	void OnTriggerLeftReleased(const FInputActionValue& Value);
	void OnTriggerRightReleased(const FInputActionValue& Value);
	void OnTrackpadLeft(const FInputActionValue& Value);
	void OnTrackpadRight(const FInputActionValue& Value);
	void OnMenu(const FInputActionValue& Value);
	void OnMenuLeftPressed(const FInputActionValue& Value) { HandleMenuPressed(true); }
	void OnMenuRightPressed(const FInputActionValue& Value) { HandleMenuPressed(false); }
	void OnMenuLeftReleased(const FInputActionValue& Value) { HandleMenuReleased(true); }
	void OnMenuRightReleased(const FInputActionValue& Value) { HandleMenuReleased(false); }
	void OnDesktopMissile(const FInputActionValue& Value);
	void HandleMenuPressed(bool bLeftHand);
	void HandleMenuReleased(bool bLeftHand);
	void SetPaused(bool bPause);

	/** メニューボタンの長押し判定(手ごと)。長押しでポーズした/ポーズを解いた押下は、離してもミサイルを撃たない */
	FTimerHandle MenuHoldTimer[2];
	bool bMenuPressConsumed[2] = { false, false };
	void OnLook(const FInputActionValue& Value);
	void OnDesktopReload(const FInputActionValue& Value);

	void HandleGrip(bool bLeftHand);
	void HandleTriggerPressed(bool bLeftHand);
	void HandleTriggerReleased(bool bLeftHand);
	void HandleTrackpad(bool bLeftHand);
	bool IsDominant(bool bLeftHand) const { return bLeftHand == bLeftHanded; }

	/** 実際に使う割り当て(アセットか、起動時に作ったもの) */
	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MappingContext;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UInputAction>> CreatedActions;

	/** 左右の手に持っている銃(二丁拳銃、設計書 3章) */
	UPROPERTY(Transient)
	TObjectPtr<AGunBase> LeftGun;

	UPROPERTY(Transient)
	TObjectPtr<AGunBase> RightGun;

	/** 空いた手で両手持ちに添えている銃と、予備マガジンを挿す先の銃 */
	UPROPERTY(Transient)
	TObjectPtr<AGunBase> SupportedGun;

	UPROPERTY(Transient)
	TObjectPtr<AGunBase> MagazineTargetGun;

	/** 特殊武器と持ち替えて台に戻した拳銃(特殊武器を失ったら手に戻す) */
	UPROPERTY(Transient)
	TObjectPtr<AGunBase> LeftSwappedGun;

	UPROPERTY(Transient)
	TObjectPtr<AGunBase> RightSwappedGun;

	TObjectPtr<AGunBase>& SwappedGunIn(bool bLeftHand) { return bLeftHand ? LeftSwappedGun : RightSwappedGun; }

	/** 銃を手に持たせる(撃ち切りの通知もつなぐ) */
	void GrabInto(bool bLeftHand, AGunBase* Gun);

	/** その手の近くにある、持たれていない特殊武器 */
	AGunBase* FindSpecialWeaponNear(USceneComponent* Hand) const;

	void LoseSpecialWeapon(bool bLeftHand);

	UFUNCTION()
	void HandleGunDepleted(AGunBase* Gun);

	TObjectPtr<AGunBase>& GunIn(bool bLeftHand) { return bLeftHand ? LeftGun : RightGun; }
	AGunBase* GunIn(bool bLeftHand) const { return bLeftHand ? LeftGun.Get() : RightGun.Get(); }
	USceneComponent* GetSideHand(bool bLeftHand) const { return GetHand(IsDominant(bLeftHand)); }
	static EControllerHand GetSideControllerHand(bool bLeftHand) { return bLeftHand ? EControllerHand::Left : EControllerHand::Right; }

	UPROPERTY(Transient)
	TObjectPtr<AMagazine> HeldMagazine;

	float Health = 100.f;
	bool bCanTakeDamage = false;
	bool bDesktopMode = false;
	bool bSupporting = false;
	double DamageTime = -1000.0;
	FTimerHandle VignetteTimer;
	FTimerHandle MagazineTimer;
	FTimerHandle HapticTimer;
};
