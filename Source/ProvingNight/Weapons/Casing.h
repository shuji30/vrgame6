#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Casing.generated.h"

class UStaticMeshComponent;

/**
 * 撃つたびに銃の右へ飛ぶ薬莢(設計書 5章)。銃がいくつか持って使い回す(オブジェクトプール)。
 * 床にだけ当たり、一定時間で見えなくなって次の出番を待つ
 */
UCLASS()
class PROVINGNIGHT_API ACasing : public AActor
{
	GENERATED_BODY()

public:
	ACasing();

	/** 指定の位置から飛ばす。速度は cm/秒、回転は度/秒 */
	void Launch(const FTransform& Start, const FVector& Velocity, const FVector& AngularVelocityDeg);

	/** 隠して待機に戻す */
	void Deactivate();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Casing")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** 飛んでから消えるまで(秒) */
	UPROPERTY(EditDefaultsOnly, Category = "Casing", meta = (ClampMin = "0.1"))
	float LifeTime = 3.f;

	/** 薬莢の大きさ(cm)。直径と長さ */
	UPROPERTY(EditDefaultsOnly, Category = "Casing")
	FVector2D SizeCm = FVector2D(0.95f, 1.9f);

	UPROPERTY(EditDefaultsOnly, Category = "Casing")
	FLinearColor Color = FLinearColor(0.85f, 0.6f, 0.2f);

private:
	FTimerHandle LifeTimer;
};
