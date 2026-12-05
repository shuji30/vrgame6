#include "Enemies/EnemyExplosion.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	// 破片の数の上限(コンストラクタで作るため固定)
	constexpr int32 MaxDebris = 64;
}

AEnemyExplosion::AEnemyExplosion()
{
	PrimaryActorTick.bCanEverTick = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	// 火の玉は光る材質(弾の軌跡と同じ)。なければ基本の材質のまま
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowFinder(TEXT("/Game/Weapons/Materials/M_Tracer.M_Tracer"));
	if (GlowFinder.Succeeded())
	{
		FireballMaterial = GlowFinder.Object;
	}

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Fireball = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Fireball"));
	Fireball->SetupAttachment(Root);
	Fireball->SetStaticMesh(SphereFinder.Object);
	Fireball->SetMaterial(0, MatFinder.Object);
	Fireball->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Fireball->CastShadow = false;
	Fireball->SetVisibility(false);

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Root);
	Light->SetLightColor(FLinearColor(1.f, 0.5f, 0.15f));
	Light->SetAttenuationRadius(800.f);
	Light->SetCastShadows(false);
	Light->SetIntensity(0.f);
	Light->SetVisibility(false);

	// 破片は上限の数だけ作り、DebrisCount の数だけ使う
	for (int32 i = 0; i < MaxDebris; ++i)
	{
		UStaticMeshComponent* Piece = CreateDefaultSubobject<UStaticMeshComponent>(*FString::Printf(TEXT("Debris%02d"), i));
		Piece->SetupAttachment(Root);
		Piece->SetStaticMesh(CubeFinder.Object);
		Piece->SetMaterial(0, MatFinder.Object);
		Piece->CastShadow = false;
		// 床や壁にだけ当たる。射線、プレイヤー、敵弾には関わらない
		Piece->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
		Piece->SetCollisionObjectType(ECC_PhysicsBody);
		Piece->SetCollisionResponseToAllChannels(ECR_Ignore);
		Piece->SetCollisionResponseToChannel(ECC_WorldStatic, ECR_Block);
		Piece->SetGenerateOverlapEvents(false);
		Piece->SetSimulatePhysics(false);
		Piece->SetVisibility(false);
		Debris.Add(Piece);
	}
}

void AEnemyExplosion::BeginPlay()
{
	Super::BeginPlay();
	if (FireballMaterial)
	{
		Fireball->SetMaterial(0, FireballMaterial);
	}
	FireballMid = Fireball->CreateAndSetMaterialInstanceDynamic(0);
	if (FireballMid)
	{
		FireballMid->SetVectorParameterValue(TEXT("Color"), FireballColor);
	}
	for (int32 i = 0; i < Debris.Num(); ++i)
	{
		DebrisMaterials.Add(Debris[i]->CreateAndSetMaterialInstanceDynamic(0));
		if (i >= DebrisCount)
		{
			Debris[i]->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		}
	}
}

void AEnemyExplosion::Play(const FVector& Location, const FLinearColor& Color, float Scale)
{
	Finish();
	bPlaying = true;
	CurrentScale = Scale;
	StartTime = GetWorld()->GetTimeSeconds();
	SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);

	Fireball->SetVisibility(true);
	Light->SetVisibility(true);
	UpdateFlash();
	GetWorldTimerManager().SetTimer(FlashTimer, this, &AEnemyExplosion::UpdateFlash, UpdateInterval, true);

	const int32 Count = FMath::Min(DebrisCount, Debris.Num());
	for (int32 i = 0; i < Count; ++i)
	{
		UStaticMeshComponent* Piece = Debris[i];
		const float Size = FMath::FRandRange(DebrisSizeRange.X, DebrisSizeRange.Y) * Scale;
		// 破片は敵の色と、焦げた色を混ぜる
		if (UMaterialInstanceDynamic* Mid = DebrisMaterials.IsValidIndex(i) ? DebrisMaterials[i].Get() : nullptr)
		{
			Mid->SetVectorParameterValue(TEXT("Color"), (i % 3 == 0) ? FLinearColor(0.05f, 0.05f, 0.06f) : Color);
		}
		const FVector Dir = FMath::VRand();
		Piece->SetWorldLocationAndRotation(Location + Dir * Size, FMath::VRand().Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
		Piece->SetWorldScale3D(FVector(Size / 100.f, Size / 100.f * FMath::FRandRange(0.3f, 1.f), Size / 100.f * FMath::FRandRange(0.2f, 0.8f)));
		Piece->SetVisibility(true);
		Piece->SetSimulatePhysics(true);
		Piece->SetPhysicsLinearVelocity(Dir * FMath::FRandRange(DebrisSpeedRange.X, DebrisSpeedRange.Y) * Scale + FVector(0.f, 0.f, DebrisUpSpeed));
		Piece->SetPhysicsAngularVelocityInDegrees(FMath::VRand() * DebrisSpinDegrees);
	}
	GetWorldTimerManager().SetTimer(FinishTimer, this, &AEnemyExplosion::Finish, DebrisLifeTime, false);
}

void AEnemyExplosion::UpdateFlash()
{
	const float Elapsed = static_cast<float>(GetWorld()->GetTimeSeconds() - StartTime);
	// 火の玉: すばやく広がり、最後は少し縮んで消える
	const float A = FMath::Clamp(Elapsed / FireballDuration, 0.f, 1.f);
	const float Grow = FMath::InterpEaseOut(0.2f, 1.f, FMath::Min(1.f, A * 2.f), 3.f) * (A > 0.6f ? FMath::Lerp(1.f, 0.6f, (A - 0.6f) / 0.4f) : 1.f);
	Fireball->SetWorldScale3D(FVector(FireballSize * CurrentScale * Grow / 100.f));
	Fireball->SetVisibility(A < 1.f);

	const float L = FMath::Clamp(Elapsed / LightDuration, 0.f, 1.f);
	Light->SetIntensity(LightIntensity * FMath::Square(1.f - L));

	if (A >= 1.f && L >= 1.f)
	{
		Light->SetVisibility(false);
		GetWorldTimerManager().ClearTimer(FlashTimer);
	}
}

void AEnemyExplosion::Finish()
{
	GetWorldTimerManager().ClearTimer(FlashTimer);
	GetWorldTimerManager().ClearTimer(FinishTimer);
	Fireball->SetVisibility(false);
	Light->SetIntensity(0.f);
	Light->SetVisibility(false);
	for (UStaticMeshComponent* Piece : Debris)
	{
		Piece->SetSimulatePhysics(false);
		Piece->SetVisibility(false);
		// 物理で外れた親子付けを戻す
		Piece->AttachToComponent(GetRootComponent(), FAttachmentTransformRules::KeepWorldTransform);
		Piece->SetRelativeLocation(FVector::ZeroVector);
	}
	bPlaying = false;
}
