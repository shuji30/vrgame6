#include "Data/GunDataAsset.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

UGunDataAsset::UGunDataAsset()
{
	// 仮素材: XR テンプレートの銃声
	static ConstructorHelpers::FObjectFinder<USoundBase> FireSoundFinder(TEXT("/Game/XRFramework/Audio/Fire_Cue.Fire_Cue"));
	if (FireSoundFinder.Succeeded())
	{
		FireSound = FireSoundFinder.Object;
		DryFireSound = FireSoundFinder.Object;
	}
}
