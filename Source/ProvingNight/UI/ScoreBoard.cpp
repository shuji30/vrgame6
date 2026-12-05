#include "UI/ScoreBoard.h"
#include "Core/ShooterGameState.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "UI/TextStyle.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	UTextRenderComponent* MakeText(AActor* Owner, const TCHAR* Name, USceneComponent* Parent, float Size, float Z)
	{
		UTextRenderComponent* Text = Owner->CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(Parent);
		// 板の正面(-X 側、プレイヤーの方)に向ける
		Text->SetRelativeLocationAndRotation(FVector(-12.f, 0.f, Z), FRotator(0.f, 180.f, 0.f));
		Text->SetHorizontalAlignment(EHTA_Center);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(Size);
		Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TextStyle::ApplyUnlit(Text);
		return Text;
	}
}

AScoreBoard::AScoreBoard()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	Panel = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Panel"));
	Panel->SetupAttachment(GetRootComponent());
	Panel->SetStaticMesh(CubeFinder.Object);
	Panel->SetMaterial(0, MatFinder.Object);
	// 幅12m × 高さ6m の暗い板(白一色の広い面は避ける)
	Panel->SetRelativeScale3D(FVector(0.2f, 12.f, 6.f));
	Panel->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// 20m 先から読める大きさ
	HeadlineText = MakeText(this, TEXT("HeadlineText"), GetRootComponent(), 130.f, 180.f);
	MessageText = MakeText(this, TEXT("MessageText"), GetRootComponent(), 50.f, 60.f);
	ScoreText = MakeText(this, TEXT("ScoreText"), GetRootComponent(), 80.f, -50.f);
	ComboText = MakeText(this, TEXT("ComboText"), GetRootComponent(), 55.f, -150.f);
	LastScoreText = MakeText(this, TEXT("LastScoreText"), GetRootComponent(), 55.f, -230.f);
}

void AScoreBoard::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* Mid = Panel->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), PanelColor);
	}
	if (AShooterGameState* GS = GetWorld()->GetGameState<AShooterGameState>())
	{
		GS->OnScoreChanged.AddDynamic(this, &AScoreBoard::RefreshScore);
	}
	ScoreText->SetTextRenderColor(ScoreColor);
	ComboText->SetTextRenderColor(ScoreColor);
	MessageText->SetTextRenderColor(FColor(200, 200, 210));
	RefreshScore();
	LastScoreText->SetText(FText::GetEmpty());
}

void AScoreBoard::SetHeadline(const FText& Text, const FColor& Color)
{
	HeadlineText->SetText(Text);
	HeadlineText->SetTextRenderColor(Color);
}

void AScoreBoard::SetMessage(const FText& Text)
{
	MessageText->SetText(Text);
}

void AScoreBoard::RefreshScore()
{
	const AShooterGameState* GS = GetWorld() ? GetWorld()->GetGameState<AShooterGameState>() : nullptr;
	if (!GS)
	{
		return;
	}
	ScoreText->SetText(FText::FromString(FString::Printf(TEXT("SCORE %d"), GS->GetScore())));
	ComboText->SetText(FText::FromString(FString::Printf(TEXT("COMBO x%d"), GS->GetComboMultiplier())));
	if (GS->GetLastAwarded() != 0)
	{
		LastScoreText->SetText(FText::FromString(FString::Printf(TEXT("%+d%s"), GS->GetLastAwarded(), GS->WasLastBullseye() ? TEXT("  BULLSEYE") : TEXT(""))));
		LastScoreText->SetTextRenderColor(GS->WasLastBullseye() ? BullseyeColor : ScoreColor);
	}
	else
	{
		LastScoreText->SetText(FText::GetEmpty());
	}
}
