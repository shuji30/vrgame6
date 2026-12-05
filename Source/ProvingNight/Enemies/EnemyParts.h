#pragma once

#include "CoreMinimal.h"
#include "Components/StaticMeshComponent.h"

/** 敵の仮モデルの部品作りを共通化する */
namespace EnemyParts
{
	/** 銃の射線(Visibility)だけを止める当たり判定にする */
	inline void SetShootableCollision(UPrimitiveComponent* Part)
	{
		Part->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Part->SetCollisionObjectType(ECC_WorldDynamic);
		Part->SetCollisionResponseToAllChannels(ECR_Ignore);
		Part->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
		Part->SetGenerateOverlapEvents(false);
	}

	/** BasicShapes の部品を作る。SizeCm は見た目の大きさ(cm)、BasicShapes は 100cm 基準 */
	inline UStaticMeshComponent* Make(AActor* Owner, const TCHAR* Name, USceneComponent* Parent, UStaticMesh* Mesh, UMaterialInterface* Mat,
		const FVector& SizeCm, const FVector& LocationCm, const FRotator& Rotation, bool bShootable)
	{
		UStaticMeshComponent* Part = Owner->CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetMaterial(0, Mat);
		Part->SetRelativeLocationAndRotation(LocationCm, Rotation);
		Part->SetRelativeScale3D(SizeCm / 100.f);
		Part->CastShadow = false;
		if (bShootable)
		{
			SetShootableCollision(Part);
		}
		else
		{
			Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Part->SetGenerateOverlapEvents(false);
		}
		return Part;
	}
}
