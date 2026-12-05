#include "UI/MenuBoard.h"
#include "Core/SettingsSubsystem.h"
#include "Enemies/EnemyParts.h"
#include "UI/TextStyle.h"
#include "Components/StaticMeshComponent.h"
#include "Components/TextRenderComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// 板の正面は -X(プレイヤーの方)。読む人から見て右が +Y
	constexpr float FrontX = -4.f;
	constexpr float RowTopZ = 45.f;
	constexpr float RowStep = 17.f;
	constexpr float ScoresTopZ = -78.f;
	constexpr float ScoreStep = 13.f;

	UTextRenderComponent* MakeText(AActor* Owner, const FName Name, USceneComponent* Parent, float Size, const FVector& Location, EHorizTextAligment Align)
	{
		UTextRenderComponent* Text = Owner->CreateDefaultSubobject<UTextRenderComponent>(Name);
		Text->SetupAttachment(Parent);
		Text->SetRelativeLocationAndRotation(Location, FRotator(0.f, 180.f, 0.f));
		Text->SetHorizontalAlignment(Align);
		Text->SetVerticalAlignment(EVRTA_TextCenter);
		Text->SetWorldSize(Size);
		Text->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		TextStyle::ApplyUnlit(Text);
		return Text;
	}

	const TCHAR* RowNames[AMenuBoard::NumRows] = { TEXT("HAND"), TEXT("POSTURE"), TEXT("RELOAD"), TEXT("SOUND FX"), TEXT("MUSIC"), TEXT("VIBRATION") };
}

AMenuBoard::AMenuBoard()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));

	// 幅1.7m × 高さ2.3m の暗い板。弾は板では止めない(ボタンだけが当たる)
	Panel = EnemyParts::Make(this, TEXT("Panel"), GetRootComponent(), CubeFinder.Object, MatFinder.Object,
		FVector(3.f, 170.f, 235.f), FVector(0.f, 0.f, -30.f), FRotator::ZeroRotator, false);

	SettingsTitle = MakeText(this, TEXT("SettingsTitle"), GetRootComponent(), 13.f, FVector(FrontX, 0.f, 70.f), EHTA_Center);
	SettingsTitle->SetText(FText::FromString(TEXT("SETTINGS  (SHOOT < >)")));

	for (int32 Row = 0; Row < NumRows; ++Row)
	{
		const float Z = RowTopZ - Row * RowStep;
		UTextRenderComponent* Label = MakeText(this, *FString::Printf(TEXT("RowLabel%d"), Row), GetRootComponent(), 9.f, FVector(FrontX, -78.f, Z), EHTA_Left);
		Label->SetText(FText::FromString(RowNames[Row]));
		RowLabels.Add(Label);
		RowValues.Add(MakeText(this, *FString::Printf(TEXT("RowValue%d"), Row), GetRootComponent(), 9.f, FVector(FrontX, 38.f, Z), EHTA_Center));
		for (int32 Dir = 0; Dir < 2; ++Dir)
		{
			const float Y = Dir == 0 ? 0.f : 76.f;
			// 円柱は高さ方向(Z)が厚み。Pitch 90 で板の正面へ向ける
			UStaticMeshComponent* Button = EnemyParts::Make(this, *FString::Printf(TEXT("Button%d_%d"), Row, Dir), GetRootComponent(),
				CylinderFinder.Object, MatFinder.Object, FVector(15.f, 15.f, 2.f), FVector(-3.f, Y, Z), FRotator(90.f, 0.f, 0.f), true);
			Buttons.Add(Button);
			UTextRenderComponent* Arrow = MakeText(this, *FString::Printf(TEXT("Arrow%d_%d"), Row, Dir), GetRootComponent(), 10.f, FVector(-5.f, Y, Z), EHTA_Center);
			Arrow->SetText(FText::FromString(Dir == 0 ? TEXT("<") : TEXT(">")));
			Arrow->SetTextRenderColor(FColor(10, 10, 16));
		}
	}

	ScoresTitle = MakeText(this, TEXT("ScoresTitle"), GetRootComponent(), 12.f, FVector(FrontX, 0.f, ScoresTopZ + 14.f), EHTA_Center);
	ScoresTitle->SetText(FText::FromString(TEXT("HIGH SCORES")));
	for (int32 i = 0; i < USettingsSubsystem::MaxHighScores; ++i)
	{
		ScoreLines.Add(MakeText(this, *FString::Printf(TEXT("ScoreLine%d"), i), GetRootComponent(), 8.f,
			FVector(FrontX, -78.f, ScoresTopZ - i * ScoreStep), EHTA_Left));
	}
}

void AMenuBoard::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* Mid = Panel->CreateAndSetMaterialInstanceDynamic(0))
	{
		Mid->SetVectorParameterValue(TEXT("Color"), PanelColor);
	}
	for (UStaticMeshComponent* Button : Buttons)
	{
		if (UMaterialInstanceDynamic* Mid = Button->CreateAndSetMaterialInstanceDynamic(0))
		{
			Mid->SetVectorParameterValue(TEXT("Color"), ButtonColor);
		}
	}
	SettingsTitle->SetTextRenderColor(ValueColor);
	ScoresTitle->SetTextRenderColor(ValueColor);
	for (UTextRenderComponent* Label : RowLabels)
	{
		Label->SetTextRenderColor(LabelColor);
	}
	for (UTextRenderComponent* Value : RowValues)
	{
		Value->SetTextRenderColor(ValueColor);
	}
	if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
	{
		SettingsHandle = Settings->OnSettingsChanged.AddUObject(this, &AMenuBoard::HandleSettingsChanged);
	}
	Refresh();
	Show(false);
}

void AMenuBoard::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (USettingsSubsystem* Settings = USettingsSubsystem::Get(this))
	{
		Settings->OnSettingsChanged.Remove(SettingsHandle);
	}
	Super::EndPlay(EndPlayReason);
}

void AMenuBoard::Show(bool bVisible)
{
	bShown = bVisible;
	SetActorHiddenInGame(!bVisible);
	SetActorEnableCollision(bVisible);
}

void AMenuBoard::SetStageId(FName InStageId)
{
	StageId = InStageId;
	Refresh();
}

void AMenuBoard::HandleSettingsChanged()
{
	Refresh(HighlightRank);
}

void AMenuBoard::Refresh(int32 NewRank)
{
	HighlightRank = NewRank;
	const USettingsSubsystem* Settings = USettingsSubsystem::Get(this);
	if (!Settings)
	{
		return;
	}
	const FPlayerSettings& S = Settings->GetSettings();
	const FString Values[NumRows] = {
		S.bLeftHanded ? TEXT("LEFT") : TEXT("RIGHT"),
		S.bSeated ? TEXT("SEATED") : TEXT("STANDING"),
		S.bSimpleReload ? TEXT("SIMPLE") : TEXT("MANUAL"),
		FString::FromInt(S.EffectsVolume),
		FString::FromInt(S.MusicVolume),
		S.bHaptics ? TEXT("ON") : TEXT("OFF"),
	};
	for (int32 Row = 0; Row < NumRows; ++Row)
	{
		RowValues[Row]->SetText(FText::FromString(Values[Row]));
	}

	const TArray<FHighScoreEntry> Entries = Settings->GetHighScores(StageId);
	for (int32 i = 0; i < ScoreLines.Num(); ++i)
	{
		if (Entries.IsValidIndex(i))
		{
			const FHighScoreEntry& E = Entries[i];
			ScoreLines[i]->SetText(FText::FromString(FString::Printf(TEXT("%d. %7d  %3d%%  %s %s"),
				i + 1, E.Score, FMath::RoundToInt(E.Accuracy * 100.f), *E.Date.ToString(TEXT("%Y/%m/%d")), E.bCleared ? TEXT("CLEAR") : TEXT(""))));
		}
		else
		{
			ScoreLines[i]->SetText(FText::FromString(FString::Printf(TEXT("%d. ---"), i + 1)));
		}
		ScoreLines[i]->SetTextRenderColor(i + 1 == HighlightRank ? NewRecordColor : LabelColor);
	}
}

bool AMenuBoard::ReceiveShot_Implementation(const FShotHitInfo& Hit)
{
	if (!bShown)
	{
		return false;
	}
	const int32 Index = Buttons.IndexOfByKey(Hit.HitComponent.Get());
	if (Index == INDEX_NONE)
	{
		return false;
	}
	const double Now = GetWorld()->GetTimeSeconds();
	if (Now - LastPressTime < PressCooldown)
	{
		return false;
	}
	LastPressTime = Now;
	ChangeRow(Index / 2, (Index % 2) == 0 ? -1 : 1);
	if (ClickSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ClickSound, Hit.HitLocation);
	}
	// メニューの操作は命中率に数えない
	return false;
}

FVector AMenuBoard::GetButtonLocation(int32 Index) const
{
	return Buttons.IsValidIndex(Index) ? Buttons[Index]->GetComponentLocation() : GetActorLocation();
}

void AMenuBoard::ChangeRow(int32 Row, int32 Direction)
{
	USettingsSubsystem* Settings = USettingsSubsystem::Get(this);
	if (!Settings)
	{
		return;
	}
	FPlayerSettings S = Settings->GetSettings();
	switch (Row)
	{
	case 0: S.bLeftHanded = !S.bLeftHanded; break;
	case 1: S.bSeated = !S.bSeated; break;
	case 2: S.bSimpleReload = !S.bSimpleReload; break;
	case 3: S.EffectsVolume = FMath::Clamp(S.EffectsVolume + Direction * VolumeStep, 0, 100); break;
	case 4: S.MusicVolume = FMath::Clamp(S.MusicVolume + Direction * VolumeStep, 0, 100); break;
	case 5: S.bHaptics = !S.bHaptics; break;
	default: return;
	}
	Settings->SetSettings(S);
}
