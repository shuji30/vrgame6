#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/Damageable.h"
#include "Data/EnemyDataAsset.h"
#include "EnemyBase.generated.h"

class UEnemyDataAsset;
class AEnemyBase;
class AEnemySpawner;
class UProceduralMeshComponent;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FOnEnemyDefeated, AEnemyBase*, Enemy, int32, Score, bool, bBullseye);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FOnEnemyDeactivated, AEnemyBase*, Enemy);

/** 出現時に渡す値 */
struct FEnemyActivation
{
	FVector SpawnLocation = FVector::ZeroVector;
	/** 停止する位置。出現位置と同じなら動かない */
	FVector HoldLocation = FVector::ZeroVector;
	/** プレイヤーの頭の位置を返す相手 */
	TWeakObjectPtr<AActor> Player;
	TWeakObjectPtr<AEnemySpawner> Spawner;
};

/**
 * 敵の基底クラス(設計書 7章)。体力・弱点・ロックオンサイトを持つ。
 * オブジェクトプールで再利用するため、生成・破棄ではなく Activate / Deactivate で出し入れする
 */
UCLASS(Abstract)
class PROVINGNIGHT_API AEnemyBase : public AActor, public IDamageable
{
	GENERATED_BODY()

public:
	AEnemyBase();

	virtual void ActivateEnemy(const FEnemyActivation& Activation);

	/** 場から下げてプールに戻す。撃破・引っ込み・シーン終了のどれでも呼ぶ */
	virtual void DeactivateEnemy();

	bool IsActive() const { return bActive; }

	/** 出現から引っ込むまでの時間を止める(チュートリアルで撃つまで残すとき) */
	void ClearLifeTime();

	/** 撃ってはいけない標的か(青い標的)。ミサイルの爆風は巻き込まない */
	virtual bool IsFriendly() const { return false; }

	virtual bool ReceiveShot_Implementation(const FShotHitInfo& Hit) override;

	/** 撃破の通知。GameState がスコアを、スポナーが残数を更新する */
	UPROPERTY(BlueprintAssignable, Category = "Enemy")
	FOnEnemyDefeated OnDefeated;

	/** 場から下がった通知(撃破でも引っ込みでも) */
	UPROPERTY(BlueprintAssignable, Category = "Enemy")
	FOnEnemyDeactivated OnDeactivated;

	const FEnemyStats& GetStats() const;

	/** ロックオンサイトの残り時間(0〜1)。攻撃態勢でなければ負 */
	UFUNCTION(BlueprintCallable, Category = "Enemy")
	float GetAttackWarningAlpha() const;

protected:
	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** 命中位置が弱点か */
	virtual bool IsWeakpointHit(const FShotHitInfo& Hit) const { return false; }

	/** 縮み切った瞬間の攻撃。子クラスで書く */
	virtual void PerformAttack() {}

	/** ロックオンサイトの猶予(秒)。ボスのように段階で変えるときは子クラスで書き換える */
	virtual float GetAttackWarningTime() const { return GetStats().AttackWarningTime; }

	/** 移動を Tick で進めるとき true を返す */
	virtual bool UpdateMovement(float DeltaSeconds) { return false; }

	/** 攻撃の予約(攻撃間隔のあとロックオンサイトを出す) */
	void ScheduleNextAttack();
	void BeginAttackWarning();
	void CancelAttackWarning();

	/** 引っ込む(撃破なし) */
	void Retreat();

	FVector GetPlayerHeadLocation() const;

	/** 体の色を一瞬変える */
	void FlashHit(bool bWeakpoint);
	void RestoreColor();
	void RefreshTickState();

	UPROPERTY(VisibleAnywhere, Category = "Enemy")
	TObjectPtr<USceneComponent> Root;

	/** ロックオンサイトの輪 */
	UPROPERTY(VisibleAnywhere, Category = "Enemy|LockOn")
	TObjectPtr<UProceduralMeshComponent> LockOnRing;

	/** 値の Data Asset。未設定ならクラスの初期値 DefaultStats を使う */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	TObjectPtr<UEnemyDataAsset> EnemyData;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy")
	FEnemyStats DefaultStats;

	/** 色を変える対象の材質(子クラスが作って入れる) */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> BodyMaterials;

	TArray<FLinearColor> BodyBaseColors;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	FLinearColor HitFlashColor = FLinearColor(1.f, 0.45f, 0.1f);

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	FLinearColor WeakpointFlashColor = FLinearColor(1.f, 0.9f, 0.2f);

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	float HitFlashDuration = 0.08f;

	/** 命中音(仮素材) */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	TObjectPtr<USoundBase> HitSound;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	float HitSoundPitch = 3.f;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	float WeakpointHitSoundPitch = 4.f;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	float HitSoundVolume = 0.4f;

	/** 弱点に当たったときの音。未設定なら命中音 */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	TObjectPtr<USoundBase> WeakpointHitSound;

	/** 撃破音。未設定なら命中音 */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	TObjectPtr<USoundBase> DefeatSound;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	float DefeatSoundPitch = 0.6f;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	float DefeatSoundVolume = 0.6f;

	/** 破壊演出の破片の色と大きさの倍率 */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback")
	FLinearColor ExplosionColor = FLinearColor(0.9f, 0.05f, 0.1f);

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|Feedback", meta = (ClampMin = "0.1"))
	float ExplosionScale = 1.f;

	/** ロックオンサイトの大きさ(cm、半径)。開始と終了 */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn")
	float RingStartRadius = 120.f;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn")
	float RingEndRadius = 40.f;

	/** 輪の太さ(半径に対する比) */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn", meta = (ClampMin = "0.01", ClampMax = "0.9"))
	float RingThicknessRatio = 0.08f;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn", meta = (ClampMin = "8"))
	int32 RingSegments = 48;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn")
	FLinearColor RingColorSafe = FLinearColor(0.1f, 1.f, 0.2f);

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn")
	FLinearColor RingColorMid = FLinearColor(1.f, 0.9f, 0.1f);

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn")
	FLinearColor RingColorDanger = FLinearColor(1.f, 0.1f, 0.05f);

	/** 視界の外で攻撃態勢に入ったときの警告音 */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn")
	TObjectPtr<USoundBase> WarningSound;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn")
	float WarningSoundPitch = 1.8f;

	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn")
	float WarningSoundVolume = 0.5f;

	/** この角度(度)より外にいたら警告音を鳴らす */
	UPROPERTY(EditDefaultsOnly, Category = "Enemy|LockOn")
	float OffscreenWarningAngle = 50.f;

	FEnemyActivation CurrentActivation;
	float Health = 0.f;
	bool bActive = false;
	bool bAttackWarning = false;
	double AttackWarningStart = 0.0;

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> RingMaterial;

	FTimerHandle AttackTimer;
	FTimerHandle LifeTimer;
	FTimerHandle FlashTimer;

private:
	void BuildRingMesh();
	void UpdateRing();
};
