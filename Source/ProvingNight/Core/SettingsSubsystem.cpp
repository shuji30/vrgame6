#include "Core/SettingsSubsystem.h"
#include "ProvingNight.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"

namespace
{
	const TCHAR* SlotName = TEXT("ProvingNight");
	constexpr int32 UserIndex = 0;
}

void USettingsSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
#if !UE_BUILD_SHIPPING
	bReadOnly = FParse::Param(FCommandLine::Get(), TEXT("PNAutoTest"));
#endif
	if (!bReadOnly && UGameplayStatics::DoesSaveGameExist(SlotName, UserIndex))
	{
		Data = Cast<UProvingNightSaveGame>(UGameplayStatics::LoadGameFromSlot(SlotName, UserIndex));
	}
	if (!Data)
	{
		Data = Cast<UProvingNightSaveGame>(UGameplayStatics::CreateSaveGameObject(UProvingNightSaveGame::StaticClass()));
	}
#if !UE_BUILD_SHIPPING
	// 自動テストはチュートリアルを終えた状態で始める(-PNAutoTestTutorial のときだけ未完了)
	if (bReadOnly)
	{
		Data->bTutorialDone = !FParse::Param(FCommandLine::Get(), TEXT("PNAutoTestTutorial"));
	}
#endif
	UE_LOG(LogProvingNight, Log, TEXT("Settings: loaded (tutorial %s, %d stages with scores)"),
		Data->bTutorialDone ? TEXT("done") : TEXT("not done"), Data->HighScores.Num());
}

USettingsSubsystem* USettingsSubsystem::Get(const UObject* WorldContext)
{
	const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
	const UGameInstance* GI = World ? World->GetGameInstance() : nullptr;
	return GI ? GI->GetSubsystem<USettingsSubsystem>() : nullptr;
}

void USettingsSubsystem::SetSettings(const FPlayerSettings& NewSettings)
{
	Data->Settings = NewSettings;
	Data->Settings.EffectsVolume = FMath::Clamp(Data->Settings.EffectsVolume, 0, 100);
	Data->Settings.MusicVolume = FMath::Clamp(Data->Settings.MusicVolume, 0, 100);
	Save();
	OnSettingsChanged.Broadcast();
}

void USettingsSubsystem::MarkTutorialDone()
{
	Data->bTutorialDone = true;
	Save();
}

int32 USettingsSubsystem::AddHighScore(FName StageId, int32 Score, float Accuracy, bool bCleared)
{
	FStageHighScores* Stage = Data->HighScores.FindByPredicate([StageId](const FStageHighScores& S) { return S.StageId == StageId; });
	if (!Stage)
	{
		Stage = &Data->HighScores.AddDefaulted_GetRef();
		Stage->StageId = StageId;
	}
	FHighScoreEntry Entry;
	Entry.Score = Score;
	Entry.Accuracy = Accuracy;
	Entry.Date = FDateTime::Now();
	Entry.bCleared = bCleared;

	// 同点なら先に出した記録を上にする
	int32 Rank = Stage->Entries.IndexOfByPredicate([Score](const FHighScoreEntry& E) { return Score > E.Score; });
	if (Rank == INDEX_NONE)
	{
		Rank = Stage->Entries.Num();
	}
	if (Rank >= MaxHighScores)
	{
		return 0;
	}
	Stage->Entries.Insert(Entry, Rank);
	if (Stage->Entries.Num() > MaxHighScores)
	{
		Stage->Entries.SetNum(MaxHighScores);
	}
	Save();
	return Rank + 1;
}

TArray<FHighScoreEntry> USettingsSubsystem::GetHighScores(FName StageId) const
{
	const FStageHighScores* Stage = Data->HighScores.FindByPredicate([StageId](const FStageHighScores& S) { return S.StageId == StageId; });
	return Stage ? Stage->Entries : TArray<FHighScoreEntry>();
}

void USettingsSubsystem::Save()
{
	if (bReadOnly)
	{
		return;
	}
	if (!UGameplayStatics::SaveGameToSlot(Data, SlotName, UserIndex))
	{
		UE_LOG(LogProvingNight, Warning, TEXT("Settings: save failed"));
	}
}
