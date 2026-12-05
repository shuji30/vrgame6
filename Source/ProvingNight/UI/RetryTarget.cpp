#include "UI/RetryTarget.h"
#include "Enemies/EnemyParts.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "UI/TextStyle.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

ARetryTarget::ARetryTarget()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Disc = EnemyParts::Make(this, TEXT("Disc"), GetRootComponent(), CylinderFinder.Object, MatFinder.Object,
		FVector(60.f, 60.f, 3.f), FVector::ZeroVector, FRotator(90.f, 0.f, 0.f), true);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(GetRootComponent());
	// X がプレイヤーの方を向く前提で、文字を手前に向ける
	Label->SetRelativeLocation(FVector(3.f, 0.f, 45.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(12.f);
	Label->SetText(FText::FromString(TEXT("SHOOT TO RETRY")));
	Label->SetTextRenderColor(FColor(0, 220, 255));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TextStyle::ApplyUnlit(Label);
}

void ARetryTarget::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* Mid = Disc->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), DiscColor);
	}
	Show(false);
}

void ARetryTarget::Show(bool bVisible)
{
	bShown = bVisible;
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
}

void ARetryTarget::SetLabel(const FText& Text)
{
	Label->SetText(Text);
}

bool ARetryTarget::ReceiveShot_Implementation(const FShotHitInfo& Hit)
{
	if (!bShown)
	{
		return false;
	}
	Show(false);
	OnShot.Broadcast();
	return false;
}
