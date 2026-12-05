#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "GunStand.generated.h"

class AGunBase;
class UStaticMeshComponent;
class USoundBase;

/** 手元の台。上に銃を置き、放した銃はここに戻る(設計書 2章「手元の銃を掴むと開始」) */
UCLASS()
class PROVINGNIGHT_API AGunStand : public AActor
{
	GENERATED_BODY()

public:
	AGunStand();

	AGunBase* GetGun() const { return Gun; }

	/** 武器箱を壊したときに、特殊武器を台の上に出す(設計書 4章)。前に出ていて誰も持っていないものは消す */
	AGunBase* SpawnSpecialWeapon(TSubclassOf<AGunBase> Class);

	/** 台の上の(持たれていない)特殊武器を消す。やり直しのとき */
	void ClearSpecialWeapon();

protected:
	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category = "Stand")
	TObjectPtr<UStaticMeshComponent> Table;

	/** 銃を置く位置 */
	UPROPERTY(VisibleAnywhere, Category = "Stand")
	TObjectPtr<USceneComponent> GunPoint;

	UPROPERTY(EditDefaultsOnly, Category = "Stand")
	TSubclassOf<AGunBase> GunClass;

	/** 二丁拳銃用のもう1丁(設計書 3章)。反対の手で掴む。未設定なら置かない */
	UPROPERTY(VisibleAnywhere, Category = "Stand")
	TObjectPtr<USceneComponent> SecondGunPoint;

	UPROPERTY(EditDefaultsOnly, Category = "Stand")
	TSubclassOf<AGunBase> SecondGunClass;

	/** 特殊武器を出す位置(拳銃の少し上に浮かせる) */
	UPROPERTY(VisibleAnywhere, Category = "Stand")
	TObjectPtr<USceneComponent> SpecialGunPoint;

	/** 特殊武器が出たときの音 */
	UPROPERTY(EditDefaultsOnly, Category = "Stand")
	TObjectPtr<USoundBase> SpecialAppearSound;

	UPROPERTY(EditDefaultsOnly, Category = "Stand")
	FLinearColor TableColor = FLinearColor(0.05f, 0.06f, 0.08f);

private:
	AGunBase* SpawnGun(TSubclassOf<AGunBase> Class, USceneComponent* Point);

	UPROPERTY(Transient)
	TObjectPtr<AGunBase> Gun;

	UPROPERTY(Transient)
	TObjectPtr<AGunBase> SecondGun;

	UPROPERTY(Transient)
	TObjectPtr<AGunBase> SpecialGun;
};
