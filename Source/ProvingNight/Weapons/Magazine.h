#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Magazine.generated.h"

class UStaticMeshComponent;
class UStaticMesh;

/** マガジンの状態 */
UENUM(BlueprintType)
enum class EMagazineState : uint8
{
	Held,      // 手に持っている
	Inserted,  // 銃に挿さっている
	Dropped    // 落ちている
};

/** 残弾を持つ掴める部品(設計書 7章) */
UCLASS()
class PROVINGNIGHT_API AMagazine : public AActor
{
	GENERATED_BODY()

public:
	AMagazine();

	/** 弾を満タンにする */
	void Refill(int32 Capacity);

	int32 GetAmmo() const { return Ammo; }
	bool HasAmmo() const { return Ammo > 0; }
	void ConsumeRound() { Ammo = FMath::Max(0, Ammo - 1); }

	/** 手に持つ */
	void AttachToHand(USceneComponent* Hand);

	/** 銃の差し込み口に入れる */
	void AttachToGun(USceneComponent* MagWell);

	/** 手や銃から離して落とす。一定時間で消える */
	void Drop();

	EMagazineState GetState() const { return State; }

protected:
	UPROPERTY(VisibleAnywhere, Category = "Magazine")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** 手に持つときの位置合わせ */
	UPROPERTY(EditDefaultsOnly, Category = "Magazine")
	FTransform HandOffset;

	/** 落ちてから消えるまで(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Magazine", meta = (ClampMin = "0.1"))
	float DroppedLifeTime = 5.f;

	/** Blender で作ったモデル。原点は差し込み口(銃の MagazineWell ソケットに合わせる)。未設定なら箱の仮モデル */
	UPROPERTY(EditDefaultsOnly, Category = "Magazine")
	TObjectPtr<UStaticMesh> MeshAsset;

	UPROPERTY(EditDefaultsOnly, Category = "Magazine")
	FLinearColor Color = FLinearColor(0.05f, 0.05f, 0.06f);

	virtual void BeginPlay() override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:
	int32 Ammo = 0;
	EMagazineState State = EMagazineState::Held;
};
