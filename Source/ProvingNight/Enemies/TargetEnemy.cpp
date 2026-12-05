#include "Enemies/TargetEnemy.h"
#include "Enemies/EnemyParts.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ATargetEnemy::ATargetEnemy()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// 円柱の軸(Z)を X(プレイヤーの方)に倒して円盤にする。直径40cm
	const FRotator Facing(90.f, 0.f, 0.f);
	OuterDisc = EnemyParts::Make(this, TEXT("OuterDisc"), Root, CylinderFinder.Object, MatFinder.Object, FVector(40.f, 40.f, 3.f), FVector::ZeroVector, Facing, true);
	MiddleDisc = EnemyParts::Make(this, TEXT("MiddleDisc"), Root, CylinderFinder.Object, MatFinder.Object, FVector(26.f, 26.f, 1.f), FVector(1.6f, 0.f, 0.f), Facing, false);
	CenterDisc = EnemyParts::Make(this, TEXT("CenterDisc"), Root, CylinderFinder.Object, MatFinder.Object, FVector(12.f, 12.f, 1.f), FVector(2.2f, 0.f, 0.f), Facing, false);

	// 設計書 4章: 体力25、基礎点100、出現から4秒で引っ込む
	DefaultStats.MaxHealth = 25.f;
	DefaultStats.BaseScore = 100;
	DefaultStats.LifeTime = 4.f;
	DefaultStats.AttackInterval = 0.f;
}

void ATargetEnemy::BeginPlay()
{
	Super::BeginPlay();
	BodyMaterials.Reset();
	BodyBaseColors.Reset();
	auto Add = [this](UStaticMeshComponent* Part, const FLinearColor& Color)
	{
		UMaterialInstanceDynamic* Mid = Part->CreateAndSetMaterialInstanceDynamic(0);
		BodyMaterials.Add(Mid);
		BodyBaseColors.Add(Color);
	};
	Add(OuterDisc, OuterColor);
	Add(MiddleDisc, MiddleColor);
	Add(CenterDisc, CenterColor);
	RestoreColor();
}

bool ATargetEnemy::IsWeakpointHit(const FShotHitInfo& Hit) const
{
	// 円盤の面内で、中心からの距離を見る
	const FVector Local = GetActorTransform().InverseTransformPosition(Hit.HitLocation);
	return FVector2D(Local.Y, Local.Z).Size() <= WeakpointRadius;
}
