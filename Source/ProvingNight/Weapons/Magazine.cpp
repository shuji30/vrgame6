#include "Weapons/Magazine.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AMagazine::AMagazine()
{
	PrimaryActorTick.bCanEverTick = false;

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	SetRootComponent(Mesh);
	Mesh->SetCollisionProfileName(TEXT("NoCollision"));
	Mesh->SetGenerateOverlapEvents(false);

	// 仮の形: 縦長の箱(幅3cm × 奥行き5cm × 高さ12cm)。原点は箱の中心
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	if (CubeFinder.Succeeded())
	{
		Mesh->SetStaticMesh(CubeFinder.Object);
	}
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	if (MatFinder.Succeeded())
	{
		Mesh->SetMaterial(0, MatFinder.Object);
	}
	Mesh->SetRelativeScale3D(FVector(0.05f, 0.03f, 0.12f));
}

void AMagazine::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (MeshAsset)
	{
		Mesh->SetStaticMesh(MeshAsset);
		Mesh->EmptyOverrideMaterials();
		Mesh->SetRelativeScale3D(FVector::OneVector);
	}
}

void AMagazine::BeginPlay()
{
	Super::BeginPlay();
	// 仮モデルのときだけ色を塗る。Blender のモデルはモデルの材質を使う
	if (!MeshAsset)
	{
		if (UMaterialInstanceDynamic* Mid = Mesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			Mid->SetVectorParameterValue(TEXT("Color"), Color);
		}
	}
}

void AMagazine::Refill(int32 Capacity)
{
	Ammo = Capacity;
}

void AMagazine::AttachToHand(USceneComponent* Hand)
{
	State = EMagazineState::Held;
	SetLifeSpan(0.f);
	Mesh->SetSimulatePhysics(false);
	Mesh->SetCollisionProfileName(TEXT("NoCollision"));
	AttachToComponent(Hand, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
	Mesh->SetRelativeTransform(FTransform(HandOffset.GetRotation(), HandOffset.GetLocation(), Mesh->GetRelativeScale3D()));
}

void AMagazine::AttachToGun(USceneComponent* MagWell)
{
	State = EMagazineState::Inserted;
	SetLifeSpan(0.f);
	Mesh->SetSimulatePhysics(false);
	Mesh->SetCollisionProfileName(TEXT("NoCollision"));
	AttachToComponent(MagWell, FAttachmentTransformRules::SnapToTargetNotIncludingScale);
}

void AMagazine::Drop()
{
	State = EMagazineState::Dropped;
	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	// 落ちたマガジンは床にだけ当たる。銃の射線や敵弾には関わらない
	Mesh->SetCollisionProfileName(TEXT("PhysicsActor"));
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Pawn, ECR_Ignore);
	Mesh->SetSimulatePhysics(true);
	SetLifeSpan(DroppedLifeTime);
}
