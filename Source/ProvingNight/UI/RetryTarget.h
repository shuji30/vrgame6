#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Core/Damageable.h"
#include "RetryTarget.generated.h"

class UStaticMeshComponent;
class UTextRenderComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnRetryShot);

/** 撃って選ぶ標的(タイトルの START と TUTORIAL、リザルトの RETRY と TITLE)。VR の中で銃のまま選べるようにする */
UCLASS()
class PROVINGNIGHT_API ARetryTarget : public AActor, public IDamageable
{
	GENERATED_BODY()

public:
	ARetryTarget();

	void Show(bool bVisible);

	/** 的の上の文字(タイトルでは START、リザルトでは RETRY など) */
	void SetLabel(const FText& Text);

	bool IsShown() const { return bShown; }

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
