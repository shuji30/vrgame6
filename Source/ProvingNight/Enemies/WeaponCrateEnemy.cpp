#include "Enemies/WeaponCrateEnemy.h"
#include "Enemies/EnemyParts.h"
#include "Weapons/GunStand.h"
#include "Weapons/GunBase.h"
#include "ProvingNight.h"
#include "EngineUtils.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AWeaponCrateEnemy::AWeaponCrateEnemy()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// 50cm 角の箱に、黒い帯を十字に巻く
	Box = EnemyParts::Make(this, TEXT("Box"), Root, CubeFinder.Object, MatFinder.Object, FVector(50.f, 50.f, 40.f), FVector::ZeroVector, FRotator::ZeroRotator, true);
	BandA = EnemyParts::Make(this, TEXT("BandA"), Root, CubeFinder.Object, MatFinder.Object, FVector(51.f, 10.f, 41.f), FVector::ZeroVector, FRotator::ZeroRotator, false);
	BandB = EnemyParts::Make(this, TEXT("BandB"), Root, CubeFinder.Object, MatFinder.Object, FVector(10.f, 51.f, 41.f), FVector::ZeroVector, FRotator::ZeroRotator, false);

	// 設計書 4章: 体力25、得点0、出現して8秒で消える
	DefaultStats.MaxHealth = 25.f;
	DefaultStats.BaseScore = 0;
	DefaultStats.LifeTime = 8.f;
	DefaultStats.AttackInterval = 0.f;

	ExplosionColor = FLinearColor(1.f, 0.6f, 0.05f);
	ExplosionScale = 1.2f;
}

void AWeaponCrateEnemy::BeginPlay()
{
	Super::BeginPlay();
	BodyMaterials.Reset();
	BodyBaseColors.Reset();
	auto Add = [this](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		BodyMaterials.Add(Part->CreateAndSetMaterialInstanceDynamic(0));
		BodyBaseColors.Add(Color);
	};
	Add(Box, BoxColor);
	Add(BandA, BandColor);
	Add(BandB, BandColor);
	RestoreColor();
}

bool AWeaponCrateEnemy::UpdateMovement(float DeltaSeconds)
{
	if (!IsActive())
	{
		return false;
	}
	// 武器箱は少ないので、Tick でゆっくり回して目立たせる
	AddActorLocalRotation(FRotator(0.f, SpinDegrees * DeltaSeconds, 0.f));
	return true;
}

bool AWeaponCrateEnemy::ReceiveShot_Implementation(const FShotHitInfo& Hit)
{
	const bool bWasActive = IsActive();
	const bool bResult = Super::ReceiveShot_Implementation(Hit);
	// 壊れた(撃破で下がった)ら特殊武器を出す
	if (bWasActive && !IsActive())
	{
		GiveReward();
	}
	return bResult;
}

void AWeaponCrateEnemy::GiveReward()
{
	if (RewardClasses.Num() == 0)
	{
		return;
	}
	const TSubclassOf<AGunBase> Reward = RewardClasses[FMath::RandRange(0, RewardClasses.Num() - 1)];
	for (TActorIterator<AGunStand> It(GetWorld()); It; ++It)
	{
		It->SpawnSpecialWeapon(Reward);
		UE_LOG(LogProvingNight, Log, TEXT("Weapon crate: %s"), *GetNameSafe(Reward.Get()));
		break;
	}
}
