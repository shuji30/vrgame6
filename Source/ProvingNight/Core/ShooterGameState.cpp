#include "Core/ShooterGameState.h"
#include "Engine/World.h"

void AShooterGameState::HandleEnemyDefeated(AEnemyBase* Enemy, int32 BaseScore, bool bBullseye)
{
	const double Now = GetWorld()->GetTimeSeconds();
	Combo = (Now - LastKillTime <= ComboWindow) ? Combo + 1 : 1;
	LastKillTime = Now;
	MaxCombo = FMath::Max(MaxCombo, Combo);

	// 誤射(負の点)は倍率をかけずに引き、コンボも切る
	if (BaseScore < 0)
	{
		LastAwarded = BaseScore;
		Score = FMath::Max(0, Score + BaseScore);
		ResetCombo();
	}
	else
	{
		LastAwarded = BaseScore * GetComboMultiplier();
		Score += LastAwarded;
	}
	bLastBullseye = bBullseye;
	OnScoreChanged.Broadcast();
}

int32 AShooterGameState::GetComboMultiplier() const
{
	return FMath::Clamp(Combo, 1, MaxComboMultiplier);
}

void AShooterGameState::RegisterShot(bool bHit)
{
	++ShotsFired;
	ShotsHit += bHit ? 1 : 0;
}

float AShooterGameState::GetAccuracy() const
{
	return ShotsFired > 0 ? static_cast<float>(ShotsHit) / ShotsFired : 0.f;
}

void AShooterGameState::ResetCombo()
{
	Combo = 0;
	LastKillTime = -1000.0;
	OnScoreChanged.Broadcast();
}

int32 AShooterGameState::AddClearBonus(float RemainingHealth)
{
	const int32 Bonus = FMath::RoundToInt(FMath::Max(0.f, RemainingHealth) * BonusPerHealth + GetAccuracy() * BonusForFullAccuracy);
	Score += Bonus;
	OnScoreChanged.Broadcast();
	return Bonus;
}

void AShooterGameState::ResetAll()
{
	Score = 0;
	Combo = 0;
	MaxCombo = 0;
	ShotsFired = 0;
	ShotsHit = 0;
	LastAwarded = 0;
	LastKillTime = -1000.0;
	OnScoreChanged.Broadcast();
}
