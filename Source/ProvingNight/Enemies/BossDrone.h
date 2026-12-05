#pragma once

#include "CoreMinimal.h"
#include "Enemies/EnemyBase.h"
#include "BossDrone.generated.h"

class UStaticMeshComponent;
class UMaterialInterface;

/**
 * ステージ1のボス: 大型ドローン(設計書 15章)。体力1000を3段階に分け、段階ごとに弱点と攻撃を変える。
 * 1: 正面に浮いて3連射、弱点は下のセンサー / 2: 左右に動いて5連射、護衛を2機、弱点は左右のローター基部(予告中に光る)/
 * 3: 装甲を開いて横薙ぎの光線と5連射、護衛をさらに2機、弱点は中のコア
 */
UCLASS()
class PROVINGNIGHT_API ABossDrone : public AEnemyBase
{
	GENERATED_BODY()

public:
	ABossDrone();

	virtual void ActivateEnemy(const FEnemyActivation& Activation) override;
	virtual void DeactivateEnemy() override;
	virtual bool ReceiveShot_Implementation(const FShotHitInfo& Hit) override;

	/** 今の段階(1〜3) */
	int32 GetBossPhase() const { return BossPhase; }

	/** 確認用: 今の弱点の位置 */
	FVector GetWeakpointLocation() const;

protected:
	virtual void BeginPlay() override;
	virtual bool IsWeakpointHit(const FShotHitInfo& Hit) const override;
	virtual bool UpdateMovement(float DeltaSeconds) override;
	virtual void PerformAttack() override;
	virtual float GetAttackWarningTime() const override;

	// --- 部品(仮素材。+X がプレイヤーの方) ---
	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> Dome;

	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> Arms;

	/** 段階2の弱点 */
	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> LeftRotorBase;

	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> RightRotorBase;

	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TArray<TObjectPtr<UStaticMeshComponent>> RotorBlades;

	/** 段階1の弱点 */
	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> Sensor;

	/** 段階3で開く装甲板と、中の弱点 */
	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> LeftArmor;

	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> RightArmor;

	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> Core;

	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> LeftGun;

	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> RightGun;

	/** 頭上の体力バー(背景と中身) */
	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> HealthBarBack;

	UPROPERTY(VisibleAnywhere, Category = "Boss")
	TObjectPtr<UStaticMeshComponent> HealthBarFill;

	/** 横薙ぎの光線と、通る高さの予告線(ワールド座標に置く) */
	UPROPERTY(VisibleAnywhere, Category = "Boss|Laser")
	TObjectPtr<UStaticMeshComponent> Laser;

	UPROPERTY(VisibleAnywhere, Category = "Boss|Laser")
	TObjectPtr<UStaticMeshComponent> LaserPreview;

	/** 光る部品(センサー、コア、光線、予告線、体力バー)の材質。発光する材質(M_Tracer)を Blueprint で入れる。未設定なら普通の材質 */
	UPROPERTY(EditDefaultsOnly, Category = "Boss")
	TObjectPtr<UMaterialInterface> GlowMaterial;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Color")
	FLinearColor BodyColor = FLinearColor(0.1f, 0.1f, 0.13f);

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Color")
	FLinearColor ArmorColor = FLinearColor(0.22f, 0.23f, 0.27f);

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Color")
	FLinearColor WeakpointColor = FLinearColor(1.f, 0.f, 0.6f);

	/** 弱点でないときの、センサーとローター基部の色 */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Color")
	FLinearColor DimColor = FLinearColor(0.18f, 0.05f, 0.14f);

	/** 段階2で、攻撃の予告中にローター基部が光る色 */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Color")
	FLinearColor RotorGlowColor = FLinearColor(1.f, 0.3f, 0.9f);

	/** 光る材質に掛ける色(暗めの値で十分に光る) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Color")
	FLinearColor CoreGlowColor = FLinearColor(1.5f, 0.15f, 0.05f);

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Color")
	FLinearColor LaserColor = FLinearColor(2.f, 0.05f, 0.02f);

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Color")
	FLinearColor HealthBarColor = FLinearColor(1.2f, 0.1f, 0.4f);

	// --- 段階 ---
	/** 段階2・3に入る体力 */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase")
	float Phase2Health = 650.f;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase")
	float Phase3Health = 300.f;

	/** 段階の切り替わりで無敵になる時間(秒)。この間に装甲が開く */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase", meta = (ClampMin = "0.1"))
	float PhaseTransitionTime = 2.f;

	/** 弱点以外に当てたときのダメージ倍率 */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase", meta = (ClampMin = "0"))
	float NonWeakpointDamageMultiplier = 0.25f;

	/** ロックオンサイトの猶予(秒)。段階1、段階2以降 */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase", meta = (ClampMin = "0.1"))
	float Phase1WarningTime = 2.f;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Phase", meta = (ClampMin = "0.1"))
	float LaterWarningTime = 1.5f;

	// --- 移動 ---
	/** 出現位置をこの分だけ高くして、そこから降りてくる(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Movement")
	float ApproachRise = 350.f;

	/** 降りてきて止まるまでの時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Movement", meta = (ClampMin = "0.1"))
	float ApproachTime = 3.f;

	/** 着いてから最初の攻撃までの時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Movement", meta = (ClampMin = "0"))
	float FirstAttackDelay = 1.5f;

	/** 上下に漂う幅(cm)と周期(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Movement")
	float BobAmplitude = 30.f;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Movement", meta = (ClampMin = "0.1"))
	float BobPeriod = 4.f;

	/** 段階2以降の左右の動きの幅(cm)と周期(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Movement")
	float StrafeAmplitude = 400.f;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Movement", meta = (ClampMin = "0.1"))
	float StrafePeriod = 7.f;

	/** 左右に動くときに傾く最大の角度(度) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Movement", meta = (ClampMin = "0", ClampMax = "30"))
	float MaxBankDegrees = 10.f;

	/** プロペラの回る速さ(度/秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Movement")
	float RotorSpinDegrees = 1440.f;

	// --- 攻撃 ---
	/** 連射の数: 段階1、段階2以降 */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Attack", meta = (ClampMin = "1"))
	int32 Phase1BurstCount = 3;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Attack", meta = (ClampMin = "1"))
	int32 LaterBurstCount = 5;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Attack", meta = (ClampMin = "0.02"))
	float BurstInterval = 0.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Attack", meta = (ClampMin = "0"))
	float BurstSpreadDegrees = 4.f;

	/** 護衛(ドローン)のクラス。段階2と3の始まりに EscortsPerPhase 機ずつ呼ぶ */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Attack")
	TSubclassOf<AEnemyBase> EscortClass;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Attack", meta = (ClampMin = "0"))
	int32 EscortsPerPhase = 2;

	/** 横薙ぎの光線: プレイヤーの位置で床から通る高さ(cm)、払う幅(cm、片側)、払う時間(秒)、ダメージ、太さ(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Laser")
	float LaserHeight = 125.f;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Laser")
	float LaserSweepHalfWidth = 300.f;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Laser", meta = (ClampMin = "0.1"))
	float LaserSweepTime = 1.2f;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Laser", meta = (ClampMin = "0"))
	float LaserDamage = 25.f;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Laser", meta = (ClampMin = "0.5"))
	float LaserThickness = 8.f;

	/** 頭がこの分だけ光線より低ければ当たらない(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Laser", meta = (ClampMin = "0"))
	float LaserHitMargin = 10.f;

	/** 予告線を置く位置(プレイヤーの前、cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Laser")
	float LaserPreviewDistance = 100.f;

	// --- 撃破 ---
	/** 撃破のときに重ねる爆発の数と、広がり(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Boss|Defeat", meta = (ClampMin = "1"))
	int32 DefeatExplosionCount = 5;

	UPROPERTY(EditDefaultsOnly, Category = "Boss|Defeat")
	float DefeatExplosionSpread = 160.f;

private:
	void SetupColors();
	void SetPartColor(UStaticMeshComponent* Part, const FLinearColor& Color);
	void UpdateWeakpointColors();
	void UpdateHealthBar();
	void BeginPhaseTransition(int32 NextPhase);
	void FinishPhaseTransition();
	void SpawnEscorts();
	void FireOneShot();
	void StartLaser();
	void UpdateLaser();
	void StopLaser();
	void UpdateLaserPreview();
	void Defeat(const FShotHitInfo& Hit);
	/** 光線の基準: プレイヤーの足元(スポナーの位置)と、ボスからプレイヤーへの向き */
	FTransform GetPlayerFrame() const;

	int32 BossPhase = 1;
	bool bArrived = false;
	bool bTransitioning = false;
	double TransitionStart = 0.0;
	int32 TransitionTarget = 1;
	double MoveStartTime = 0.0;
	double HoverStartTime = 0.0;
	FVector ApproachStart = FVector::ZeroVector;
	float LastStrafe = 0.f;
	/** 左右の動きの経過時間(段階2以降だけ進める) */
	float StrafeTime = 0.f;
	bool bLastWarning = false;
	float RotorAngle = 0.f;
	/** 装甲の開き具合(0 = 閉、1 = 開) */
	float ArmorOpen = 0.f;

	/** 段階3は光線と連射を交互に出す */
	bool bNextAttackIsLaser = true;
	bool bLaserPending = false;
	bool bSweeping = false;
	bool bLaserHitThisSweep = false;
	double SweepStart = 0.0;
	float SweepDirection = 1.f;
	float LastSweepLateral = 0.f;

	int32 BurstRemaining = 0;
	FTimerHandle FirstAttackTimer;
	FTimerHandle BurstTimer;
	FTimerHandle TransitionTimer;

	/** 部品ごとの材質(色を変えるため)。BodyMaterials の番号 */
	TMap<UStaticMeshComponent*, int32> PartMaterialIndex;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> LaserMid;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> PreviewMid;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> HealthBarMid;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> CoreMid;
};
