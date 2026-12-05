#pragma once

#include "CoreMinimal.h"
#include "Enemies/EnemyBase.h"
#include "CarEnemy.generated.h"

class UStaticMeshComponent;
class UStaticMesh;
class AScrollingScenery;

/**
 * 追跡車(設計書 23章、テストステージ「追跡戦」)。屋根に銃座を載せた無人の警備車両。
 * 遠くから道路を追い上げてきて、一定の距離で左右に蛇行しながら銃座から連射する。弱点は銃座の頭(センサー)
 */
UCLASS()
class PROVINGNIGHT_API ACarEnemy : public AEnemyBase
{
	GENERATED_BODY()

public:
	ACarEnemy();

	virtual void ActivateEnemy(const FEnemyActivation& Activation) override;

	/** タイヤに当たったら横転させる(設計書 23章)。それ以外は通常のダメージ */
	virtual bool ReceiveShot_Implementation(const FShotHitInfo& Hit) override;

	/** 確認用: 狙うタイヤの位置(プレイヤー側の前輪) */
	FVector GetTireAimLocation() const;

protected:
	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;
	virtual bool IsWeakpointHit(const FShotHitInfo& Hit) const override;
	virtual bool UpdateMovement(float DeltaSeconds) override;
	virtual void PerformAttack() override;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UStaticMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TArray<TObjectPtr<UStaticMeshComponent>> Wheels;

	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UStaticMeshComponent> TurretBarrel;

	/** 弱点 */
	UPROPERTY(VisibleAnywhere, Category = "Car")
	TObjectPtr<UStaticMeshComponent> TurretHead;

	/** Blender で作った車体。原点は路面、前(-X)がプレイヤーの方。未設定なら箱 */
	UPROPERTY(EditDefaultsOnly, Category = "Car")
	TObjectPtr<UStaticMesh> BodyMeshAsset;

	UPROPERTY(EditDefaultsOnly, Category = "Car")
	FLinearColor BodyColor = FLinearColor(0.06f, 0.065f, 0.075f);

	UPROPERTY(EditDefaultsOnly, Category = "Car")
	FLinearColor TurretColor = FLinearColor(0.15f, 0.15f, 0.18f);

	UPROPERTY(EditDefaultsOnly, Category = "Car")
	FLinearColor TurretHeadColor = FLinearColor(1.f, 0.f, 0.6f);

	/** 止まる位置のまわりを動く幅(cm)。X が前後、Y が左右(プレイヤーへ向いた向きで) */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Movement")
	FVector2D WeaveAmplitude = FVector2D(400.f, 500.f);

	/** 動く速さ(1秒あたりの往復数)。X が前後、Y が左右 */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Movement")
	FVector2D WeaveFrequency = FVector2D(0.22f, 0.35f);

	/** 左右に動くときに車体が回る最大の角度(度)と、傾く最大の角度(度) */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Movement", meta = (ClampMin = "0", ClampMax = "45"))
	float MaxSteerDegrees = 20.f;

	UPROPERTY(EditDefaultsOnly, Category = "Car|Movement", meta = (ClampMin = "0", ClampMax = "20"))
	float MaxRollDegrees = 6.f;

	/** 追尾の遅れ: 乗っている車の加速度(cm/秒²)にかけて、離れる距離(cm)にする。1.5 なら 1m/s² あたり 1.5m */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Movement", meta = (ClampMin = "0"))
	float PursuitLag = 1.5f;

	/** 追尾で前後に動く量の上限(cm)と、荷台に近づける限界(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Movement", meta = (ClampMin = "0"))
	float MaxPursuitOffset = 1500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Car|Movement", meta = (ClampMin = "100"))
	float MinDistance = 700.f;

	/** 車輪の回る速さ(度/秒)。背景が流れる速さに合わせる */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Movement")
	float WheelSpinDegrees = 3000.f;

	/** 着いてから最初の攻撃までの時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Attack")
	float FirstAttackDelay = 1.f;

	UPROPERTY(EditDefaultsOnly, Category = "Car|Attack", meta = (ClampMin = "1"))
	int32 BurstCount = 4;

	UPROPERTY(EditDefaultsOnly, Category = "Car|Attack", meta = (ClampMin = "0.02"))
	float BurstInterval = 0.15f;

	UPROPERTY(EditDefaultsOnly, Category = "Car|Attack", meta = (ClampMin = "0"))
	float BurstSpreadDegrees = 3.f;

	/** タイヤに当たったとみなす範囲: 路面からの高さ(cm)と、車の中心から左右へこれより外側(cm)。車輪の部品に当たった場合も含む */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Crash", meta = (ClampMin = "0"))
	float CrashTireHitHeight = 70.f;

	UPROPERTY(EditDefaultsOnly, Category = "Car|Crash", meta = (ClampMin = "0"))
	float CrashTireMinLateral = 55.f;

	/** 横転してから爆発するまでの時間(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Crash", meta = (ClampMin = "0.2"))
	float CrashDuration = 1.8f;

	/** 転がる角度の合計(度) */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Crash")
	float CrashRollDegrees = 540.f;

	/** 跳ね上がる高さ(cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Crash", meta = (ClampMin = "0"))
	float CrashHopHeight = 150.f;

	/** 転がる軸の高さ(車体の中心、cm) */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Crash", meta = (ClampMin = "0"))
	float CrashPivotHeight = 85.f;

	/** 爆発までに後ろへ取り残される距離(cm)と、撃たれた側へ流れる距離(cm)、車体が回る角度(度) */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Crash", meta = (ClampMin = "0"))
	float CrashFallBack = 2500.f;

	UPROPERTY(EditDefaultsOnly, Category = "Car|Crash")
	float CrashSideDrift = 350.f;

	UPROPERTY(EditDefaultsOnly, Category = "Car|Crash")
	float CrashYawDegrees = 35.f;

	/** タイヤで倒したときの得点の倍率 */
	UPROPERTY(EditDefaultsOnly, Category = "Car|Crash", meta = (ClampMin = "0"))
	float CrashScoreMultiplier = 1.5f;

private:
	void FireOneShot();
	bool IsTireHit(const FShotHitInfo& Hit, float& OutSide) const;
	void StartCrash(float Side);
	void UpdateCrash();
	void FinishCrash();

	bool bCrashing = false;
	double CrashStartTime = 0.0;
	/** 撃たれた側(車から見て +1 か -1) */
	float CrashSide = 1.f;
	float CrashBaseDistance = 0.f;
	float CrashBaseLateral = 0.f;
	FVector CrashBaseLocation = FVector::ZeroVector;
	float CrashBaseYaw = 0.f;
	float LastDistance = 0.f;
	void SpinWheels(float DeltaSeconds);

	/** 追跡戦の流れる道路(あれば道路に沿って走る) */
	TWeakObjectPtr<AScrollingScenery> Scenery;
	float LastLateral = 0.f;

	bool bMoving = false;
	FTimerHandle FirstAttackTimer;
	FTimerHandle BurstTimer;
	int32 BurstRemaining = 0;
	FVector ApproachStart = FVector::ZeroVector;
	float ApproachDuration = 1.f;
	double MoveStartTime = 0.0;
	FVector2D WeavePhase = FVector2D::ZeroVector;
	FVector LastLocation = FVector::ZeroVector;
	float WheelAngle = 0.f;
};
