#pragma once

#include "CoreMinimal.h"
#include "Components/TextRenderComponent.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"

/** 3D 空間の文字表示の共通設定。コンストラクタの中で呼ぶ */
namespace TextStyle
{
	/** 照明に左右されず読める発光表示(Unlit)にする */
	inline void ApplyUnlit(UTextRenderComponent* Text)
	{
		static ConstructorHelpers::FObjectFinder<UMaterialInterface> UnlitFinder(TEXT("/Engine/EngineMaterials/UnlitText.UnlitText"));
		if (UnlitFinder.Succeeded())
		{
			Text->SetTextMaterial(UnlitFinder.Object);
		}
		Text->CastShadow = false;
	}
}
