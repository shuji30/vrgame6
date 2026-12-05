#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/Damageable.h"
#include "RetryTarget.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRetryShot);

/** リザルトで出す「撃つと再挑戦」の標的。VR の中で銃のまま選べるようにする */
UCLASS()
class PROVINGNIGHT_API ARetryTarget : public AActor, public IDamageable
{
	GENERATED_BODY()

public:
	ARetryTarget();

	void Show(bool bVisible);

	virtual bool ReceiveShot_Implementation(const FShotHitInfo& Hit) override;

	UPROPERTY(BlueprintAssignable, Category = "Retry")
	FOnRetryShot OnShot;

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Retry")
	TObjectPtr<UStaticMeshComponent> Disc;

	UPROPERTY(VisibleAnywhere, Category = "Retry")
	TObjectPtr<UTextRenderComponent> Label;

	UPROPERTY(EditDefaultsOnly, Category = "Retry")
	FLinearColor DiscColor = FLinearColor(0.f, 0.6f, 0.9f);

private:
	bool bShown = false;
};
