#include "UI/LevelTravelTarget.h"
#include "Core/ShooterGameMode.h"
#include "Enemies/EnemyParts.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "UI/TextStyle.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

ALevelTravelTarget::ALevelTravelTarget()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Disc = EnemyParts::Make(this, TEXT("Disc"), GetRootComponent(), CylinderFinder.Object, MatFinder.Object,
		FVector(50.f, 50.f, 3.f), FVector::ZeroVector, FRotator(90.f, 0.f, 0.f), true);

	Label = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Label"));
	Label->SetupAttachment(GetRootComponent());
	// X がプレイヤーの方を向く前提で、文字を手前に向ける
	Label->SetRelativeLocation(FVector(3.f, 0.f, 40.f));
	Label->SetHorizontalAlignment(EHTA_Center);
	Label->SetVerticalAlignment(EVRTA_TextCenter);
	Label->SetWorldSize(11.f);
	Label->SetTextRenderColor(FColor(255, 150, 30));
	Label->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TextStyle::ApplyUnlit(Label);
}

void ALevelTravelTarget::BeginPlay()
{
	Super::BeginPlay();
	Label->SetText(FText::FromString(FString::Printf(TEXT("SHOOT: %s"), *LabelText)));
	if (UMaterialInstanceDynamic* Mid = Disc->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), DiscColor);
	}
	UpdateVisibility();
	GetWorldTimerManager().SetTimer(CheckTimer, this, &ALevelTravelTarget::UpdateVisibility, CheckInterval, true);
}

void ALevelTravelTarget::UpdateVisibility()
{
	const AShooterGameMode* GameMode = GetWorld()->GetAuthGameMode<AShooterGameMode>();
	const EShooterPhase Phase = GameMode ? GameMode->GetPhase() : EShooterPhase::WaitingForStart;
	Show(Phase == EShooterPhase::WaitingForStart || Phase == EShooterPhase::Countdown || Phase == EShooterPhase::StageClear || Phase == EShooterPhase::GameOver);
}

void ALevelTravelTarget::Show(bool bVisible)
{
	if (bShown == bVisible)
	{
		return;
	}
	bShown = bVisible;
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
}

bool ALevelTravelTarget::ReceiveShot_Implementation(const FShotHitInfo& Hit)
{
	if (!bShown || bTraveling || LevelName.IsNone())
	{
		return false;
	}
	bTraveling = true;
	UGameplayStatics::OpenLevel(this, LevelName);
	return false;
}
