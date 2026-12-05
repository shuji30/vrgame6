#include "Stage/ScrollingScenery.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

AScrollingScenery::AScrollingScenery()
{
	// 背景を毎フレームなめらかに流すため、この actor だけは Tick を使う(タイマーでは VR でカクつく)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	CubeMesh = CubeFinder.Object;
}

UStaticMeshComponent* AScrollingScenery::AddPart(USceneComponent* Segment, UStaticMesh* Mesh, UMaterialInterface* Material, int32 MaterialSlot,
	const FVector& Location, const FRotator& Rotation, const FVector& Scale)
{
	if (!Mesh)
	{
		return nullptr;
	}
	UStaticMeshComponent* Part = NewObject<UStaticMeshComponent>(this);
	Part->SetStaticMesh(Mesh);
	if (Material)
	{
		Part->SetMaterial(MaterialSlot, Material);
	}
	Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Part->SetGenerateOverlapEvents(false);
	Part->CastShadow = false;
	Part->SetMobility(EComponentMobility::Movable);
	Part->SetupAttachment(Segment);
	Part->SetRelativeLocationAndRotation(Location, Rotation);
	Part->SetRelativeScale3D(Scale);
	Part->RegisterComponent();
	return Part;
}

void AScrollingScenery::BeginPlay()
{
	Super::BeginPlay();

	BaseTransform = GetActorTransform();
	StartTime = GetWorld()->GetTimeSeconds();

	FRandomStream Rand(Seed);
	for (int32 i = 0; i < SegmentCount; ++i)
	{
		USceneComponent* Segment = NewObject<USceneComponent>(this, *FString::Printf(TEXT("Segment%02d"), i));
		Segment->SetMobility(EComponentMobility::Movable);
		Segment->SetupAttachment(GetRootComponent());
		Segment->RegisterComponent();
		Segment->SetRelativeLocation(FVector((i - SegmentsBehind) * SegmentLength, 0.f, 0.f));
		BuildSegment(Segment, i, Rand);
		Segments.Add(Segment);
	}

	if (RoadLoopSound)
	{
		RoadAudio = UGameplayStatics::SpawnSound2D(this, RoadLoopSound, RoadLoopVolume, 1.f, 0.f, nullptr, false, false);
	}
}

void AScrollingScenery::BuildSegment(USceneComponent* Segment, int32 Index, FRandomStream& Rand)
{
	const float L = SegmentLength;
	// 路面(BasicShapes の Cube は 100cm)
	AddPart(Segment, CubeMesh, RoadMaterial, 0, FVector(0.f, 0.f, RoadZ - 5.f), FRotator::ZeroRotator,
		FVector(L / 100.f, RoadHalfWidth * 2.f / 100.f, 0.1f));
	// 車線の破線: 1区画に2本ずつ
	for (const float Y : LaneLineOffsets)
	{
		for (int32 d = 0; d < 2; ++d)
		{
			const float X = -L * 0.25f + d * L * 0.5f;
			AddPart(Segment, CubeMesh, LaneLineMaterial, 0, FVector(X, Y, RoadZ + 0.5f), FRotator::ZeroRotator, FVector(L * 0.2f / 100.f, 0.12f, 0.01f));
		}
	}
	// 路肩の線とガードレール
	for (const float Side : { -1.f, 1.f })
	{
		AddPart(Segment, CubeMesh, EdgeLineMaterial, 0, FVector(0.f, Side * (RoadHalfWidth - 40.f), RoadZ + 0.5f), FRotator::ZeroRotator, FVector(L / 100.f, 0.15f, 0.01f));
		AddPart(Segment, CubeMesh, RailMaterial, 0, FVector(0.f, Side * RoadHalfWidth, RoadZ + 70.f), FRotator::ZeroRotator, FVector(L / 100.f, 0.1f, 0.35f));
		AddPart(Segment, CubeMesh, RailMaterial, 0, FVector(0.f, Side * (RoadHalfWidth + 30.f), RoadZ + 35.f), FRotator::ZeroRotator, FVector(L / 100.f, 0.5f, 0.7f));
	}
	// 街灯: 区画ごとに左右を入れ替える。腕は道路の中心へ向ける(モデルの腕は +Y)
	const float LightSide = (Index % 2 == 0) ? -1.f : 1.f;
	AddPart(Segment, StreetLightMesh, nullptr, 0, FVector(0.f, LightSide * (RoadHalfWidth + 60.f), RoadZ), FRotator(0.f, LightSide < 0.f ? 0.f : 180.f, 0.f), FVector::OneVector);
	// 標識の門
	if (GantryEvery > 0 && Index % GantryEvery == GantryEvery - 1)
	{
		AddPart(Segment, GantryMesh, nullptr, 0, FVector(0.f, 0.f, RoadZ), FRotator::ZeroRotator, FVector(RoadHalfWidth / 1000.f, RoadHalfWidth / 1000.f, 1.f));
	}
	// ビル: 道路の両側。窓の光の色は区画ごとに変える
	UMaterialInterface* Window = WindowMaterials.Num() > 0 ? WindowMaterials[Index % WindowMaterials.Num()].Get() : nullptr;
	for (const float Side : { -1.f, 1.f })
	{
		for (int32 b = 0; b < BuildingsPerSide; ++b)
		{
			const float W = Rand.FRandRange(BuildingWidthRange.X, BuildingWidthRange.Y);
			const float D = Rand.FRandRange(BuildingWidthRange.X, BuildingWidthRange.Y);
			const float H = Rand.FRandRange(BuildingHeightRange.X, BuildingHeightRange.Y);
			const float Dist = Rand.FRandRange(BuildingDistanceRange.X, BuildingDistanceRange.Y) + W * 0.5f;
			const float X = Rand.FRandRange(-L * 0.4f, L * 0.4f);
			AddPart(Segment, BuildingMesh, Window, 1, FVector(X, Side * Dist, RoadZ - 300.f), FRotator::ZeroRotator, FVector(D / 100.f, W / 100.f, H / 100.f));
		}
	}
}

void AScrollingScenery::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// 乗っている車の蛇行: 車が横に Y だけずれ、進む向きが Yaw だけ傾いたぶん、景色を逆にずらして回す(設計書 23章)
	if (SwayAmplitude > 0.f)
	{
		const float Omega = 2.f * PI / SwayPeriod;
		const float T = static_cast<float>(GetWorld()->GetTimeSeconds() - StartTime);
		const float VanY = SwayAmplitude * FMath::Sin(Omega * T);
		// 横の速さ ÷ 前へ進む速さ = 向きの傾き(ラジアン)
		const float VanYawRad = Speed > 0.f ? -SwayAmplitude * Omega * FMath::Cos(Omega * T) / Speed : 0.f;
		const FRotator WorldYaw(0.f, -FMath::RadiansToDegrees(VanYawRad) * SwayYawScale, 0.f);
		const FVector Offset = WorldYaw.RotateVector(FVector(0.f, -VanY, 0.f));
		SetActorTransform(FTransform(WorldYaw, Offset) * BaseTransform);
	}

	if (Speed <= 0.f)
	{
		return;
	}
	// 区画を +X へ流す。遠くへ流れ切ったら、車の後ろ(見えない所)へ戻す
	const float Far = (SegmentCount - SegmentsBehind) * SegmentLength;
	const float Wrap = SegmentCount * SegmentLength;
	for (USceneComponent* Segment : Segments)
	{
		FVector Loc = Segment->GetRelativeLocation();
		Loc.X += Speed * DeltaSeconds;
		if (Loc.X >= Far)
		{
			Loc.X -= Wrap;
		}
		Segment->SetRelativeLocation(Loc);
	}
}
