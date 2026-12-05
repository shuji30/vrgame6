#include "Enemies/BlueTargetEnemy.h"

ABlueTargetEnemy::ABlueTargetEnemy()
{
	// 赤い標的と一目で見分けられるよう、外側を青、中を白と水色にする
	OuterColor = FLinearColor(0.02f, 0.2f, 1.f);
	MiddleColor = FLinearColor(0.85f, 0.9f, 1.f);
	CenterColor = FLinearColor(0.2f, 0.7f, 1.f);

	// 設計書 4章: 体力1、基礎点 -300、出現から4秒で引っ込む
	DefaultStats.MaxHealth = 1.f;
	DefaultStats.BaseScore = -300;
	DefaultStats.LifeTime = 4.f;
	DefaultStats.AttackInterval = 0.f;

	ExplosionColor = FLinearColor(0.05f, 0.3f, 1.f);
}
