#include "Core/TutorialDirector.h"
#include "Core/VRShooterPawn.h"
#include "Core/SettingsSubsystem.h"
#include "Enemies/EnemyBase.h"
#include "Enemies/EnemySpawner.h"
#include "UI/ScoreBoard.h"
#include "UI/TextStyle.h"
#include "Weapons/GunBase.h"
#include "ProvingNight.h"
#include "Components/TextRenderComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

ATutorialDirector::ATutorialDirector()
{
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	Hint = CreateDefaultSubobject<UTextRenderComponent>(TEXT("Hint"));
	Hint->SetupAttachment(GetRootComponent());
	// アクターの X はプレイヤーと同じ向き。文字はプレイヤーの方(-X)へ向ける
	Hint->SetRelativeRotation(FRotator(0.f, 180.f, 0.f));
	Hint->SetHorizontalAlignment(EHTA_Center);
	Hint->SetVerticalAlignment(EVRTA_TextCenter);
	Hint->SetWorldSize(13.f);
	Hint->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	TextStyle::ApplyUnlit(Hint);
	Hint->SetHiddenInGame(true);
}

void ATutorialDirector::StartTutorial(AVRShooterPawn* InPawn, AEnemySpawner* InSpawner, AScoreBoard* InBoard)
{
	Pawn = InPawn;
	Spawner = InSpawner;
	Board = InBoard;
	if (Spawner.IsValid())
	{
		Spawner->SetPlayer(InPawn);
	}
	Hint->SetHiddenInGame(false);
	UE_LOG(LogProvingNight, Log, TEXT("Tutorial: start"));
	GetWorldTimerManager().SetTimer(CheckTimer, this, &ATutorialDirector::Check, CheckInterval, true);
	BeginStep(ETutorialStep::Shoot);
}

void ATutorialDirector::StopTutorial()
{
	GetWorldTimerManager().ClearTimer(CheckTimer);
	GetWorldTimerManager().ClearTimer(PauseTimer);
	ClearEnemies();
	Step = ETutorialStep::None;
	bWaiting = false;
	Hint->SetHiddenInGame(true);
}

void ATutorialDirector::SetHint(const FString& Text, const FColor& Color)
{
	Hint->SetText(FText::FromString(Text));
	Hint->SetTextRenderColor(Color);
	if (Board.IsValid())
	{
		Board->SetMessage(FText::FromString(Text.Replace(TEXT("\n"), TEXT("  "))));
	}
}

AEnemyBase* ATutorialDirector::SpawnTutorialEnemy(TSubclassOf<AEnemyBase> Class, float Angle, float SpawnDistance, float HoldDistance, float Height, bool bKeep)
{
	if (!Class || !Spawner.IsValid())
	{
		UE_LOG(LogProvingNight, Warning, TEXT("Tutorial: enemy class or spawner missing"));
		return nullptr;
	}
	AEnemyBase* Enemy = Spawner->SpawnExtraEnemy(Class, Angle, SpawnDistance, HoldDistance, Height);
	if (Enemy)
	{
		if (bKeep)
		{
			Enemy->ClearLifeTime();
		}
		Enemy->OnDefeated.AddUniqueDynamic(this, &ATutorialDirector::HandleEnemyDefeated);
		Spawned.Add(Enemy);
	}
	return Enemy;
}

void ATutorialDirector::ClearEnemies()
{
	for (AEnemyBase* Enemy : Spawned)
	{
		if (Enemy)
		{
			Enemy->OnDefeated.RemoveDynamic(this, &ATutorialDirector::HandleEnemyDefeated);
			if (Enemy->IsActive())
			{
				Enemy->DeactivateEnemy();
			}
		}
	}
	Spawned.Reset();
	if (Spawner.IsValid())
	{
		Spawner->StopScene();
	}
}

void ATutorialDirector::HandleEnemyDefeated(AEnemyBase* Enemy, int32 Score, bool bBullseye)
{
	if (!Enemy)
	{
		return;
	}
	Enemy->OnDefeated.RemoveDynamic(this, &ATutorialDirector::HandleEnemyDefeated);
	if (Enemy->IsFriendly())
	{
		bBlueShot = true;
		return;
	}
	++Defeated;
	if (bBullseye)
	{
		bBullseyeHit = true;
	}
	else if (Step == ETutorialStep::Bullseye)
	{
		bMissedCenter = true;
	}
}

void ATutorialDirector::BeginStep(ETutorialStep NewStep)
{
	ClearEnemies();
	Step = NewStep;
	bWaiting = false;
	Defeated = 0;
	bBullseyeHit = false;
	bMissedCenter = false;
	bBlueShot = false;
	EmptiedGun.Reset();

	const int32 Number = static_cast<int32>(NewStep);
	if (Board.IsValid() && NewStep != ETutorialStep::Done)
	{
		Board->SetHeadline(FText::FromString(FString::Printf(TEXT("TRAINING %d/5"), Number)), FColor(0, 220, 255));
	}
	UE_LOG(LogProvingNight, Log, TEXT("Tutorial: step %d"), Number);

	switch (NewStep)
	{
	case ETutorialStep::Shoot:
		SetHint(TEXT("SHOOT THE 3 TARGETS\nAIM WITH THE SIGHTS ON TOP OF THE GUN"), HintColor);
		for (const float Angle : ShootTargetAngles)
		{
			SpawnTutorialEnemy(TargetClass, Angle, TargetDistance, 0.f, TargetHeight, true);
		}
		break;
	case ETutorialStep::Reload:
		SetHint(TEXT("RELOAD: FIRST, SHOOT UNTIL THE GUN IS EMPTY"), HintColor);
		break;
	case ETutorialStep::Bullseye:
		SetHint(TEXT("HIT THE PINK CENTER\nA BULLSEYE DOUBLES THE POINTS"), HintColor);
		SpawnTutorialEnemy(TargetClass, 0.f, TargetDistance, 0.f, TargetHeight, true);
		break;
	case ETutorialStep::Blue:
		SetHint(TEXT("BLUE TARGETS ARE FRIENDLY\nDON'T SHOOT IT - LET IT GO"), HintColor);
		SpawnTutorialEnemy(BlueTargetClass, 0.f, TargetDistance, 0.f, TargetHeight, false);
		break;
	case ETutorialStep::LockOn:
		SetHint(TEXT("THE RING SHOWS WHEN A DRONE WILL FIRE\nSHOOT IT BEFORE THE RING TURNS RED"), HintColor);
		SpawnTutorialEnemy(DroneClass, 0.f, DroneSpawnDistance, DroneHoldDistance, DroneHeight, true);
		break;
	case ETutorialStep::Done:
		SetHint(TEXT("TRAINING COMPLETE"), GoodColor);
		if (Board.IsValid())
		{
			Board->SetHeadline(FText::FromString(TEXT("TRAINING COMPLETE")), GoodColor);
		}
		bWaiting = true;
		GetWorldTimerManager().SetTimer(PauseTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			StopTutorial();
			UE_LOG(LogProvingNight, Log, TEXT("Tutorial: finished"));
			OnFinished.Broadcast();
		}), StepPause * 1.5f, false);
		break;
	default:
		break;
	}
}

void ATutorialDirector::Advance()
{
	if (bWaiting)
	{
		return;
	}
	bWaiting = true;
	SetHint(TEXT("GOOD!"), GoodColor);
	if (StepSound)
	{
		UGameplayStatics::PlaySound2D(this, StepSound);
	}
	const ETutorialStep Next = static_cast<ETutorialStep>(static_cast<uint8>(Step) + 1);
	GetWorldTimerManager().SetTimer(PauseTimer, FTimerDelegate::CreateWeakLambda(this, [this, Next]()
	{
		BeginStep(Next);
	}), StepPause, false);
}

void ATutorialDirector::Check()
{
	if (bWaiting)
	{
		return;
	}
	switch (Step)
	{
	case ETutorialStep::Shoot:
		if (Defeated >= ShootTargetAngles.Num())
		{
			Advance();
		}
		break;
	case ETutorialStep::Reload:
		CheckReload();
		break;
	case ETutorialStep::Bullseye:
		if (bBullseyeHit)
		{
			Advance();
		}
		else if (bMissedCenter)
		{
			bMissedCenter = false;
			SetHint(TEXT("NOT THE CENTER - TRY AGAIN\nHIT THE PINK CENTER"), WarnColor);
			SpawnTutorialEnemy(TargetClass, 0.f, TargetDistance, 0.f, TargetHeight, true);
		}
		break;
	case ETutorialStep::Blue:
		if (bBlueShot)
		{
			bBlueShot = false;
			SetHint(TEXT("DON'T SHOOT BLUE! (-300)\nWATCH IT AND LET IT GO"), WarnColor);
			SpawnTutorialEnemy(BlueTargetClass, 0.f, TargetDistance, 0.f, TargetHeight, false);
		}
		else if (Spawned.Num() > 0 && Spawned.Last() && !Spawned.Last()->IsActive())
		{
			// 撃たずに見送れた(時間で引っ込んだ)
			Advance();
		}
		break;
	case ETutorialStep::LockOn:
		if (Defeated >= 1)
		{
			Advance();
		}
		break;
	default:
		break;
	}
}

void ATutorialDirector::CheckReload()
{
	AVRShooterPawn* P = Pawn.Get();
	if (!P)
	{
		return;
	}
	if (!EmptiedGun.IsValid())
	{
		for (const bool bLeft : { true, false })
		{
			AGunBase* Gun = P->GetHeldGun(bLeft);
			if (Gun && !Gun->IsSpecialWeapon() && Gun->GetAmmo() <= 0)
			{
				EmptiedGun = Gun;
				break;
			}
		}
		if (!EmptiedGun.IsValid())
		{
			return;
		}
	}
	AGunBase* Gun = EmptiedGun.Get();
	if (Gun->GetAmmo() >= Gun->GetMagazineSize())
	{
		Advance();
		return;
	}
	const USettingsSubsystem* Settings = USettingsSubsystem::Get(this);
	const bool bOtherHandFree = !P->GetHeldGun(true) || !P->GetHeldGun(false);
	if (Settings && Settings->GetSettings().bSimpleReload)
	{
		SetHint(TEXT("LOWER THE EMPTY GUN TO YOUR HIP\nIT RELOADS BY ITSELF"), HintColor);
	}
	else if (Gun->HasMagazine())
	{
		SetHint(TEXT("PRESS THE TRACKPAD TO DROP THE MAGAZINE\n(OR TILT THE GUN SIDEWAYS AND PRESS GRIP)"), HintColor);
	}
	else if (bOtherHandFree)
	{
		SetHint(TEXT("LOWER YOUR OTHER HAND TO YOUR HIP\nHOLD ITS TRIGGER AND PUSH THE MAGAZINE IN"), HintColor);
	}
	else
	{
		SetHint(TEXT("BOTH HANDS ARE FULL:\nTILT THE GUN SIDEWAYS AND PRESS GRIP"), HintColor);
	}
}
