#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GunBase.generated.h"

class UGunDataAsset;
class AMagazine;
class ACasing;
class AMissile;
class USoundBase;
class UMaterialInstanceDynamic;
class UHapticFeedbackEffect_Curve;
class UStaticMeshComponent;
class UPointLightComponent;
class UTextRenderComponent;
class UStaticMesh;
class UMaterialInterface;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGunGrabbed, AGunBase*, Gun);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnGunDepleted, AGunBase*, Gun);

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

	/** 銃口の位置と向き */
	FTransform GetMuzzleTransform() const;

	/** トリガー(設計書 7章の 1〜6 番) */
	void Fire();

	/** 引き金を引く・離す。連射の銃は引いている間撃ち続ける */
	void StartTrigger();
	void StopTrigger();

	/** 武器箱から出る特殊武器(設計書 4章)。予備マガジンがなく、撃ち切るか被弾すると失う */
	bool IsSpecialWeapon() const { return bSpecialWeapon; }

	/** 特殊武器を撃ち切った通知(持ち主が手から外して拳銃に戻す) */
	UPROPERTY(BlueprintAssignable, Category = "Gun")
	FOnGunDepleted OnDepleted;

	/** 銃の上の発射器からミサイルを撃つ(設計書 3章)。再装填中なら何もせず false */
	bool FireMissiles();

	bool IsMissileReady() const { return bMissileReady; }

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
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void Destroyed() override;

	/** 特殊武器か(予備マガジンなし、撃ち切るか被弾で失う) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun")
	bool bSpecialWeapon = false;

	/** 銃の上にミサイルの発射器を載せるか(特殊武器は載せない) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	bool bHasMissiles = true;

	/** 撃ち切ってから手から消えるまで(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun", meta = (ClampMin = "0"))
	float DepleteDelay = 0.3f;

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

	/** 引き金(モデルを設定したときだけ表示する) */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UStaticMeshComponent> TriggerMesh;

	/** 銃口。X 方向に撃つ(仮モデルのソケット `Muzzle` に当たる) */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<USceneComponent> Muzzle;

	/** マガジンの差し込み口 */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<USceneComponent> MagWell;

	/** 薬莢が飛び出す位置(モデルのソケット EjectPort)。Y が右 */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<USceneComponent> EjectPort;

	/** 両手持ちで反対の手を添える位置 */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<USceneComponent> SupportGrip;

	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UStaticMeshComponent> MuzzleFlashMesh;

	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UPointLightComponent> MuzzleFlashLight;

	/** ミサイルの発射器(銃の上)と、撃てるかを示すランプ */
	UPROPERTY(VisibleAnywhere, Category = "Gun|Missile")
	TObjectPtr<UStaticMeshComponent> MissilePod;

	UPROPERTY(VisibleAnywhere, Category = "Gun|Missile")
	TObjectPtr<UStaticMeshComponent> MissileLamp;

	/** 発射器に並ぶミサイル(胴体と尖った先端)。撃つと消え、再装填で戻る */
	UPROPERTY(VisibleAnywhere, Category = "Gun|Missile")
	TArray<TObjectPtr<UStaticMeshComponent>> RackMissileBodies;

	UPROPERTY(VisibleAnywhere, Category = "Gun|Missile")
	TArray<TObjectPtr<UStaticMeshComponent>> RackMissileNoses;

	/** 並ぶミサイルの尾翼(1本につき板2枚を X 字に交差させて4枚羽) */
	UPROPERTY(VisibleAnywhere, Category = "Gun|Missile")
	TArray<TObjectPtr<UStaticMeshComponent>> RackMissileFins;

	/** 弾の軌跡(銃口から着弾点まで一瞬だけ出る光の線。ワールド座標に置く) */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UStaticMeshComponent> TracerMesh;

	/** 着弾点の光 */
	UPROPERTY(VisibleAnywhere, Category = "Gun")
	TObjectPtr<UStaticMeshComponent> ImpactMesh;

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
	float MuzzleFlashIntensity = 8000.f;

	/** 軌跡と着弾の材質。発光する材質(Color パラメータ付き)を Blueprint で設定する。未設定なら基本の材質 */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Feedback")
	TObjectPtr<UMaterialInterface> TracerMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Feedback")
	FLinearColor TracerColor = FLinearColor(1.f, 0.75f, 0.3f);

	/** 軌跡を出しておく時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Feedback", meta = (ClampMin = "0.01"))
	float TracerDuration = 0.06f;

	/** 軌跡の太さ(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Feedback", meta = (ClampMin = "0.05"))
	float TracerWidth = 0.6f;

	/** 当たらなかったときの軌跡の長さ(cm)。射程いっぱいだと遠すぎて見えないので短くする */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Feedback", meta = (ClampMin = "10"))
	float TracerMissLength = 3000.f;

	/** 着弾点の光の直径(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Feedback", meta = (ClampMin = "0.1"))
	float ImpactSize = 4.f;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Feedback", meta = (ClampMin = "0.01"))
	float ImpactDuration = 0.12f;

	/** 射線のデバッグ表示(タスク6の確認用) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Debug")
	bool bDrawDebugTrace = false;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Debug")
	float DebugTraceDuration = 0.1f;

	/**
	 * Blender で作ったモデル(設計書 10章)。Frame を設定すると箱の仮モデルの代わりに使い、
	 * Frame のソケット(SOCKET_Muzzle / MagazineWell / ForeGrip / AmmoDisplay)から銃口などの位置を取る。原点は握る位置、X が銃口
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	TObjectPtr<UStaticMesh> FrameMeshAsset;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	TObjectPtr<UStaticMesh> SlideMeshAsset;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	TObjectPtr<UStaticMesh> TriggerMeshAsset;

	/**
	 * Frame のモデルの置き方。X が銃口でない他所のモデル(例: XR テンプレートの拳銃は +Y が銃口)を使うときに回す。
	 * Slide と Trigger には効かない
	 */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	FTransform FrameMeshTransform = FTransform::Identity;

	/** モデルにソケットがないとき true にし、銃口などの位置を下の値で直接決める(銃の原点から、cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	bool bUseManualPoints = false;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look", meta = (EditCondition = "bUseManualPoints"))
	FVector ManualMuzzleLocation = FVector(19.f, 0.f, 8.f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look", meta = (EditCondition = "bUseManualPoints"))
	FVector ManualMagWellLocation = FVector(-1.f, 0.f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look", meta = (EditCondition = "bUseManualPoints"))
	FVector ManualSupportGripLocation = FVector(0.f, 0.f, -6.f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look", meta = (EditCondition = "bUseManualPoints"))
	FVector ManualEjectPortLocation = FVector(4.f, 1.5f, 10.f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look", meta = (EditCondition = "bUseManualPoints"))
	FVector ManualAmmoDisplayLocation = FVector(-4.f, 0.f, 12.f);

	/** 挿したマガジンを隠す(マガジンがモデルに含まれているとき。抜くと見える) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	bool bHideInsertedMagazine = false;

	/** 残弾表示を AmmoDisplay ソケットからずらす量(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	FVector AmmoTextSocketOffset = FVector(-1.f, 0.f, 0.f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	FLinearColor BodyColor = FLinearColor(0.08f, 0.08f, 0.1f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Look")
	FLinearColor AccentColor = FLinearColor(0.f, 0.8f, 1.f);

	/** 薬莢。未設定なら飛ばさない */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Casing")
	TSubclassOf<ACasing> CasingClass;

	// --- ミサイル(設計書 3章) ---

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	TSubclassOf<AMissile> MissileClass;

	/** 1回に撃つ数、散らばる角度(度、半角)、1発ごとの間隔(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile", meta = (ClampMin = "1", ClampMax = "16"))
	int32 MissileCount = 6;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile", meta = (ClampMin = "0", ClampMax = "45"))
	float MissileSpreadDegrees = 10.f;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile", meta = (ClampMin = "0.01"))
	float MissileLaunchInterval = 0.05f;

	/** 1発のダメージと、爆発の半径(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile", meta = (ClampMin = "0"))
	float MissileDamage = 60.f;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile", meta = (ClampMin = "10"))
	float MissileRadius = 300.f;

	/** 撃ってから次に撃てるまで(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile", meta = (ClampMin = "0.1"))
	float MissileReloadTime = 8.f;

	/** 発射器の位置(銃の原点から、cm)。銃のモデルの上に載せる */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	FVector MissilePodLocation = FVector(0.f, 0.f, 11.f);

	/** ランプの色: 撃てる(緑)、再装填中(赤)。光る材質に掛けるので暗めの値にする */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	FLinearColor MissileReadyColor = FLinearColor(0.f, 0.35f, 0.05f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	FLinearColor MissileReloadingColor = FLinearColor(0.4f, 0.01f, 0.01f);

	/** 発射器の台と、並ぶミサイルの胴体、先端の色 */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	FLinearColor MissileRailColor = FLinearColor(0.12f, 0.13f, 0.15f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	FLinearColor MissileBodyColor = FLinearColor(0.6f, 0.62f, 0.65f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	FLinearColor MissileNoseColor = FLinearColor(0.8f, 0.12f, 0.08f);

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	TObjectPtr<USoundBase> MissileLaunchSound;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	float MissileLaunchVolume = 0.8f;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	float MissileHapticAmplitude = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "Gun|Missile")
	float MissileHapticDuration = 0.25f;

	/** 使い回す薬莢の数 */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Casing", meta = (ClampMin = "1"))
	int32 CasingPoolSize = 12;

	/** 飛び出す速さ(cm/秒)。銃の座標で、X が前、Y が右、Z が上 */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Casing")
	FVector CasingEjectVelocity = FVector(-40.f, 220.f, 160.f);

	/** 速さのばらつき(cm/秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Casing", meta = (ClampMin = "0"))
	float CasingEjectRandom = 40.f;

	/** 回転の速さ(度/秒)の最大 */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Casing", meta = (ClampMin = "0"))
	float CasingSpinDegrees = 1440.f;

	/** 撃ったときにスライドが後ろへ下がる距離(cm)。下がってすぐ元の位置に戻る */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Recoil", meta = (ClampMin = "0"))
	float SlideTravel = 2.5f;

	/** スライドが下がり切るまでの時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Recoil", meta = (ClampMin = "0.005"))
	float SlideBackTime = 0.025f;

	/** スライドが元の位置に戻るまでの時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Recoil", meta = (ClampMin = "0.005"))
	float SlideReturnTime = 0.06f;

	/** 反動の戻りを計算する間隔(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Gun|Recoil", meta = (ClampMin = "0.005"))
	float RecoilUpdateInterval = 0.011f;

private:
	const UGunDataAsset* GetData() const;
	bool UsesMeshAssets() const { return FrameMeshAsset != nullptr; }
	void ApplyMeshAssets();
	void UpdateAmmoText();
	void PlayHaptic(float Amplitude, float Duration);
	void StopHaptic();
	void StartRecoil();
	void UpdateRecoil();
	void HideMuzzleFlash();
	void ShowTracer(const FVector& Start, const FVector& End, bool bHit);
	void HideTracer();
	void HideImpact();
	void EjectCasing();

	void LaunchNextMissile();
	void OnMissileReloaded();
	void UpdateMissileLamp();

	UPROPERTY(Transient)
	TArray<TObjectPtr<AMissile>> MissilePool;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> MissileLampMid;

	/** 散らばる向き(銃の向きからの回転)。押した時に決め、1発ずつ撃つ */
	TArray<FRotator> PendingMissileOffsets;
	bool bMissileReady = true;
	FTimerHandle AutoFireTimer;
	FTimerHandle DepleteTimer;
	FTimerHandle MissileLaunchTimer;
	FTimerHandle MissileReloadTimer;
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
	float CurrentRecoilKick = 0.f;
	FVector SlideRestLocation = FVector::ZeroVector;

	UPROPERTY(Transient)
	TArray<TObjectPtr<ACasing>> CasingPool;
	int32 NextCasing = 0;
	FTimerHandle RecoilTimer;
	FTimerHandle FlashTimer;
	FTimerHandle TracerTimer;
	FTimerHandle ImpactTimer;
	bool bTracerShownThisShot = false;
	FTimerHandle HapticTimer;

	/** 振動エフェクト(長さごとに1つ) */
	UPROPERTY(Transient)
	TMap<float, TObjectPtr<UHapticFeedbackEffect_Curve>> HapticEffects;
};
