#pragma once

#include "CoreMinimal.h"
#include "Enemies/TargetEnemy.h"
#include "BlueTargetEnemy.generated.h"

/**
 * 青い標的(設計書 4章)。固定ターゲットに混ざって出るが、撃ってはいけない。
 * 当てると -300点でコンボも切れる(得点の処理は GameState が負の基礎点として扱う)。弱点はない
 */
UCLASS()
class PROVINGNIGHT_API ABlueTargetEnemy : public ATargetEnemy
{
	GENERATED_BODY()

public:
	ABlueTargetEnemy();

	virtual bool IsFriendly() const override { return true; }

protected:
	virtual bool IsWeakpointHit(const FShotHitInfo& Hit) const override { return false; }
};
