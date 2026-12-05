#include "Stage/ScrollingScenery.h"
#include "Components/AudioComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	/** 2次元の向き Yaw(ラジアン)で回す(UE の Yaw と同じ向き: X から Y へ) */
	FVector2D Rotate2D(const FVector2D& V, double Yaw)
	{
		const double C = FMath::Cos(Yaw);
		const double S = FMath::Sin(Yaw);
		return FVector2D(V.X * C - V.Y * S, V.X * S + V.Y * C);
	}
}

AScrollingScenery::AScrollingScenery()
{
	// 背景を毎フレームなめらかに動かすため、この actor だけは Tick を使う(タイマーでは VR でカクつく)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	GetRootComponent()->SetMobility(EComponentMobility::Movable);

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeFinder(TEXT("/Engine/BasicShapes/Cube.Cube"));
	CubeMesh = CubeFinder.Object;
}

// ---------- 道の形 ----------

void AScrollingScenery::PoseInPiece(double Curvature, double U, FVector2D& OutPos, double& OutYaw)
{
	if (FMath::Abs(Curvature) < 1e-9)
	{
		OutPos = FVector2D(U, 0.0);
		OutYaw = 0.0;
		return;
	}
	// 一定の曲がり具合の弧
	const double A = Curvature * U;
	OutPos = FVector2D(FMath::Sin(A) / Curvature, (1.0 - FMath::Cos(A)) / Curvature);
	OutYaw = A;
}

void AScrollingScenery::PoseAt(double S, FVector2D& OutPos, double& OutYaw) const
{
	if (States.Num() == 0)
	{
		OutPos = FVector2D(S, 0.0);
		OutYaw = 0.0;
		return;
	}
	const int64 Wanted = FMath::FloorToInt64(S / SegmentLength);
	const FRoadSegmentState* Found = nullptr;
	const FRoadSegmentState* Oldest = &States[0];
	const FRoadSegmentState* Newest = &States[0];
	for (const FRoadSegmentState& State : States)
	{
		if (State.Index == Wanted)
		{
			Found = &State;
		}
		Oldest = State.Index < Oldest->Index ? &State : Oldest;
		Newest = State.Index > Newest->Index ? &State : Newest;
	}
	double Curvature = 0.0;
	if (!Found)
	{
		// 置いてある区画の外: 一番古い区画の手前はまっすぐ伸ばし、一番新しい区画の先はその曲がりのまま伸ばす
		Found = Wanted < Oldest->Index ? Oldest : Newest;
		Curvature = Wanted < Oldest->Index ? 0.0 : Found->Piece.Curvature;
	}
	else
	{
		Curvature = Found->Piece.Curvature;
	}
	const double U = S - static_cast<double>(Found->Index) * SegmentLength;
	FVector2D LocalPos;
	double LocalYaw = 0.0;
	PoseInPiece(Curvature, U, LocalPos, LocalYaw);
	OutPos = Found->StartPos + Rotate2D(LocalPos, Found->StartYaw);
	OutYaw = Found->StartYaw + LocalYaw;
}

void AScrollingScenery::GetRoadPoint(float DistanceBehind, float Lateral, FVector& OutLocation, float& OutYawDegrees) const
{
	FVector2D Pos;
	double Yaw = 0.0;
	PoseAt(Distance - DistanceBehind, Pos, Yaw);
	// プレイヤー(後ろ向き)から見て右 = 進む向きの左
	const FVector2D RightOfPlayer(FMath::Sin(Yaw), -FMath::Cos(Yaw));
	const FVector2D Point = Pos + RightOfPlayer * Lateral;
	OutLocation = GetActorTransform().TransformPosition(FVector(Point.X, Point.Y, RoadZ));
	OutYawDegrees = static_cast<float>(GetActorRotation().Yaw + FMath::RadiansToDegrees(Yaw) + 180.0);
}

FRoadPiece AScrollingScenery::NextPiece()
{
	if (Plan.Num() == 0)
	{
		PlanMore();
	}
	const FRoadPiece Piece = Plan[0];
	Plan.RemoveAt(0);
	return Piece;
}

void AScrollingScenery::PlanMore()
{
	const double L = SegmentLength;
	// 直線の速さは直線が始まるたびに決める(曲がらない設定では一番遅い速さで一定)
	FRoadPiece Straight;
	if (!bEnableTurns)
	{
		Straight.SpeedKmh = CruiseSpeedKmh.X;
		Plan.Add(Straight);
		return;
	}
	Straight.SpeedKmh = PlanRand.FRandRange(CruiseSpeedKmh.X, FMath::Max(CruiseSpeedKmh.X, CruiseSpeedKmh.Y));
	const int32 Run = PlanRand.RandRange(StraightRun.X, FMath::Max(StraightRun.X, StraightRun.Y));
	for (int32 i = 0; i < Run; ++i)
	{
		Plan.Add(Straight);
	}

	// 種類を出やすさの重みで選ぶ
	float Total = 0.f;
	for (const float W : PieceWeights)
	{
		Total += FMath::Max(0.f, W);
	}
	float Pick = PlanRand.FRandRange(0.f, FMath::Max(Total, KINDA_SMALL_NUMBER));
	int32 Kind = 0;
	for (; Kind < PieceWeights.Num() - 1; ++Kind)
	{
		Pick -= FMath::Max(0.f, PieceWeights[Kind]);
		if (Pick <= 0.f)
		{
			break;
		}
	}
	const double Sign = PlanRand.FRand() < 0.5f ? -1.0 : 1.0;
	FRoadPiece Piece;
	Piece.bAllowGantry = false;
	switch (Kind)
	{
	case 0: // ゆるいカーブ
		Piece.SpeedKmh = GentleCurveSpeedKmh;
		Piece.Curvature = Sign * FMath::DegreesToRadians(GentleCurveDegrees / 4.0) / L;
		for (int32 i = 0; i < 4; ++i) { Plan.Add(Piece); }
		break;
	case 1: // S字
		Piece.SpeedKmh = SCurveSpeedKmh;
		Piece.Curvature = Sign * FMath::DegreesToRadians(SCurveDegreesPerSegment) / L;
		for (int32 i = 0; i < 3; ++i) { Plan.Add(Piece); }
		Piece.Curvature = -Piece.Curvature;
		for (int32 i = 0; i < 3; ++i) { Plan.Add(Piece); }
		break;
	case 2: // 曲がり角(大きく曲がる)
		Piece.SpeedKmh = CornerSpeedKmh;
		Piece.Curvature = Sign * FMath::DegreesToRadians(CornerDegrees / FMath::Max(1, CornerSegments)) / L;
		for (int32 i = 0; i < CornerSegments; ++i) { Plan.Add(Piece); }
		break;
	case 3: // 直進の交差点
		Piece.SpeedKmh = Straight.SpeedKmh;
		Piece.Type = ERoadPieceType::Intersection;
		Piece.bNoBuildings = true;
		Plan.Add(Piece);
		break;
	default: // 交差点で曲がる。前後の区画にはビルを置かない(横道をふさがない)
	{
		FRoadPiece Clear = Straight;
		Clear.bNoBuildings = true;
		Clear.bAllowGantry = false;
		Plan.Add(Clear);
		Piece.Type = ERoadPieceType::TurnIntersection;
		Piece.SpeedKmh = TurnSpeedKmh;
		Piece.bNoBuildings = true;
		Piece.Curvature = Sign * FMath::DegreesToRadians(90.0) / L;
		Plan.Add(Piece);
		Plan.Add(Clear);
		break;
	}
	}
}

// ---------- 部品の配置 ----------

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

UStaticMeshComponent* AScrollingScenery::AddAlong(USceneComponent* Segment, double Curvature, double U, float Forward, float Right, float Z,
	float YawOffset, UStaticMesh* Mesh, UMaterialInterface* Material, int32 MaterialSlot, const FVector& Scale)
{
	FVector2D Pos;
	double Yaw = 0.0;
	PoseInPiece(Curvature, U, Pos, Yaw);
	const FVector2D P = Pos + Rotate2D(FVector2D(Forward, Right), Yaw);
	return AddPart(Segment, Mesh, Material, MaterialSlot, FVector(P.X, P.Y, Z),
		FRotator(0.f, static_cast<float>(FMath::RadiansToDegrees(Yaw)) + YawOffset, 0.f), Scale);
}

void AScrollingScenery::BuildRoadSlices(USceneComponent* Segment, const FRoadSegmentState& State, bool bRails, bool bLaneLines)
{
	const double L = SegmentLength;
	const double K = State.Piece.Curvature;
	// 曲がっている区画は 5° ごとの短い板に分け、外側に隙間が出ないよう少し長くして重ねる
	const int32 Slices = FMath::Abs(K) > 1e-9 ? FMath::Max(1, FMath::CeilToInt(FMath::Abs(K * L) / FMath::DegreesToRadians(5.0))) : 1;
	const double SliceLen = L / Slices;
	const double Extra = 2.0 * (RoadHalfWidth + 80.0) * FMath::Tan(FMath::Abs(K * SliceLen) * 0.5) + (Slices > 1 ? 10.0 : 0.0);
	const float Len = static_cast<float>(SliceLen + Extra);
	for (int32 i = 0; i < Slices; ++i)
	{
		const double U = (i + 0.5) * SliceLen;
		// 路面(BasicShapes の Cube は 100cm)
		AddAlong(Segment, K, U, 0.f, 0.f, RoadZ - 5.f, 0.f, CubeMesh, RoadMaterial, 0, FVector(Len / 100.f, RoadHalfWidth * 2.f / 100.f, 0.1f));
		for (const float Side : { -1.f, 1.f })
		{
			// 路肩の線
			AddAlong(Segment, K, U, 0.f, Side * (RoadHalfWidth - 40.f), RoadZ + 0.5f, 0.f, CubeMesh, EdgeLineMaterial, 0, FVector(Len / 100.f, 0.15f, 0.01f));
			if (bRails)
			{
				// ガードレール
				AddAlong(Segment, K, U, 0.f, Side * RoadHalfWidth, RoadZ + 70.f, 0.f, CubeMesh, RailMaterial, 0, FVector(Len / 100.f, 0.1f, 0.35f));
				AddAlong(Segment, K, U, 0.f, Side * (RoadHalfWidth + 30.f), RoadZ + 35.f, 0.f, CubeMesh, RailMaterial, 0, FVector(Len / 100.f, 0.5f, 0.7f));
			}
		}
	}
	if (bLaneLines)
	{
		// 車線の破線: 1区画に2本ずつ
		for (const float Y : LaneLineOffsets)
		{
			for (const double U : { L * 0.25, L * 0.75 })
			{
				AddAlong(Segment, K, U, 0.f, Y, RoadZ + 0.5f, 0.f, CubeMesh, LaneLineMaterial, 0, FVector(L * 0.2f / 100.f, 0.12f, 0.01f));
			}
		}
	}
}

void AScrollingScenery::AddSignalPole(USceneComponent* Segment, const FVector2D& Pos)
{
	UMaterialInterface* Signal = SignalMaterial ? SignalMaterial.Get() : EdgeLineMaterial.Get();
	AddPart(Segment, CubeMesh, RailMaterial, 0, FVector(Pos.X, Pos.Y, RoadZ + 350.f), FRotator::ZeroRotator, FVector(0.3f, 0.3f, 7.f));
	AddPart(Segment, CubeMesh, Signal, 0, FVector(Pos.X, Pos.Y, RoadZ + 720.f), FRotator::ZeroRotator, FVector(0.5f, 0.5f, 0.5f));
}

void AScrollingScenery::BuildIntersection(USceneComponent* Segment, const FRoadSegmentState& State)
{
	const float L = SegmentLength;
	const float Mid = L * 0.5f;
	const float CW = CrossRoadHalfWidth;
	// 路面だけ敷き、ガードレールと線は横道の所で切る
	AddPart(Segment, CubeMesh, RoadMaterial, 0, FVector(Mid, 0.f, RoadZ - 5.f), FRotator::ZeroRotator, FVector(L / 100.f, RoadHalfWidth * 2.f / 100.f, 0.1f));
	const float PieceLen = Mid - CW;
	if (PieceLen > 1.f)
	{
		for (const float X : { PieceLen * 0.5f, L - PieceLen * 0.5f })
		{
			for (const float Side : { -1.f, 1.f })
			{
				AddPart(Segment, CubeMesh, EdgeLineMaterial, 0, FVector(X, Side * (RoadHalfWidth - 40.f), RoadZ + 0.5f), FRotator::ZeroRotator, FVector(PieceLen / 100.f, 0.15f, 0.01f));
				AddPart(Segment, CubeMesh, RailMaterial, 0, FVector(X, Side * RoadHalfWidth, RoadZ + 70.f), FRotator::ZeroRotator, FVector(PieceLen / 100.f, 0.1f, 0.35f));
				AddPart(Segment, CubeMesh, RailMaterial, 0, FVector(X, Side * (RoadHalfWidth + 30.f), RoadZ + 35.f), FRotator::ZeroRotator, FVector(PieceLen / 100.f, 0.5f, 0.7f));
			}
		}
	}
	// 横道(本線より少し低くして重なりのちらつきを防ぐ)と、その縁の線
	AddPart(Segment, CubeMesh, RoadMaterial, 0, FVector(Mid, 0.f, RoadZ - 5.5f), FRotator::ZeroRotator, FVector(CW * 2.f / 100.f, CrossRoadLength * 2.f / 100.f, 0.1f));
	const float SideLen = CrossRoadLength - RoadHalfWidth;
	for (const float Side : { -1.f, 1.f })
	{
		for (const float Edge : { -1.f, 1.f })
		{
			AddPart(Segment, CubeMesh, EdgeLineMaterial, 0, FVector(Mid + Edge * (CW - 40.f), Side * (RoadHalfWidth + SideLen * 0.5f), RoadZ + 0.5f),
				FRotator::ZeroRotator, FVector(0.15f, SideLen / 100.f, 0.01f));
		}
	}
	// 停止線と、四隅の信号柱
	UMaterialInterface* Signal = SignalMaterial ? SignalMaterial.Get() : EdgeLineMaterial.Get();
	for (const float Edge : { -1.f, 1.f })
	{
		AddPart(Segment, CubeMesh, Signal, 0, FVector(Mid + Edge * (CW + 100.f), 0.f, RoadZ + 0.5f), FRotator::ZeroRotator, FVector(0.3f, RoadHalfWidth * 2.f / 100.f, 0.01f));
		for (const float Side : { -1.f, 1.f })
		{
			AddSignalPole(Segment, FVector2D(Mid + Edge * (CW + 150.f), Side * (RoadHalfWidth + 150.f)));
		}
	}
}

void AScrollingScenery::BuildTurnIntersection(USceneComponent* Segment, const FRoadSegmentState& State)
{
	// 90° を1区画で曲がる弧(半径 R)。四つ角の中心は (R, 0)、広場は一辺 2R の正方形で弧と道幅をすべて覆う
	const double K = State.Piece.Curvature;
	const float Sign = K > 0.0 ? 1.f : -1.f;
	const float R = static_cast<float>(1.0 / FMath::Abs(K));
	const float H = FMath::Max(R, RoadHalfWidth + 100.f);
	const FVector2D Center(R, 0.f);
	AddPart(Segment, CubeMesh, RoadMaterial, 0, FVector(Center.X, Center.Y, RoadZ - 5.f), FRotator::ZeroRotator, FVector(H * 2.f / 100.f, H * 2.f / 100.f, 0.1f));

	// 直進側と、曲がる向きと反対側へ伸びる道(縁の線つき)
	const float Stub = CrossRoadLength;
	AddPart(Segment, CubeMesh, RoadMaterial, 0, FVector(Center.X + H + Stub * 0.5f, 0.f, RoadZ - 5.5f), FRotator::ZeroRotator, FVector(Stub / 100.f, RoadHalfWidth * 2.f / 100.f, 0.1f));
	AddPart(Segment, CubeMesh, RoadMaterial, 0, FVector(Center.X, -Sign * (H + Stub * 0.5f), RoadZ - 5.5f), FRotator::ZeroRotator, FVector(RoadHalfWidth * 2.f / 100.f, Stub / 100.f, 0.1f));
	for (const float Edge : { -1.f, 1.f })
	{
		AddPart(Segment, CubeMesh, EdgeLineMaterial, 0, FVector(Center.X + H + Stub * 0.5f, Edge * (RoadHalfWidth - 40.f), RoadZ + 0.5f), FRotator::ZeroRotator, FVector(Stub / 100.f, 0.15f, 0.01f));
		AddPart(Segment, CubeMesh, EdgeLineMaterial, 0, FVector(Center.X + Edge * (RoadHalfWidth - 40.f), -Sign * (H + Stub * 0.5f), RoadZ + 0.5f), FRotator::ZeroRotator, FVector(0.15f, Stub / 100.f, 0.01f));
	}
	// 入る所の停止線と、四隅の信号柱
	UMaterialInterface* Signal = SignalMaterial ? SignalMaterial.Get() : EdgeLineMaterial.Get();
	AddPart(Segment, CubeMesh, Signal, 0, FVector(-100.f, 0.f, RoadZ + 0.5f), FRotator::ZeroRotator, FVector(0.3f, RoadHalfWidth * 2.f / 100.f, 0.01f));
	for (const float X : { -1.f, 1.f })
	{
		for (const float Y : { -1.f, 1.f })
		{
			AddSignalPole(Segment, Center + FVector2D(X * (H + 150.f), Y * (H + 150.f)));
		}
	}
}

void AScrollingScenery::BuildSegment(int32 Slot)
{
	USceneComponent* Segment = Segments[Slot];
	// 前に置いていた部品を消す
	TArray<USceneComponent*> OldParts = Segment->GetAttachChildren();
	for (USceneComponent* Child : OldParts)
	{
		if (Child)
		{
			Child->DestroyComponent();
		}
	}

	// 区画の番号・位置・形を決め、次の区画の始まりを進めておく
	FRoadSegmentState& State = States[Slot];
	State.Index = NextIndex++;
	State.StartPos = NextStartPos;
	State.StartYaw = NextStartYaw;
	State.Piece = NextPiece();
	FVector2D EndPos;
	double EndYaw = 0.0;
	PoseInPiece(State.Piece.Curvature, SegmentLength, EndPos, EndYaw);
	NextStartPos = State.StartPos + Rotate2D(EndPos, State.StartYaw);
	NextStartYaw = State.StartYaw + EndYaw;
	Segment->SetRelativeLocationAndRotation(FVector(State.StartPos.X, State.StartPos.Y, 0.0),
		FRotator(0.0, FMath::RadiansToDegrees(State.StartYaw), 0.0));

	const double L = SegmentLength;
	const double K = State.Piece.Curvature;
	switch (State.Piece.Type)
	{
	case ERoadPieceType::Intersection:
		BuildIntersection(Segment, State);
		return;
	case ERoadPieceType::TurnIntersection:
		BuildTurnIntersection(Segment, State);
		return;
	default:
		break;
	}

	BuildRoadSlices(Segment, State, true, true);
	// 街灯: 区画ごとに左右を入れ替える。腕は道路の中心へ向ける(モデルの腕は +Y)
	const float LightSide = (State.Index % 2 == 0) ? -1.f : 1.f;
	AddAlong(Segment, K, 0.0, 0.f, LightSide * (RoadHalfWidth + 60.f), RoadZ, LightSide < 0.f ? 0.f : 180.f, StreetLightMesh, nullptr, 0, FVector::OneVector);
	// 標識の門(まっすぐな区画だけ)
	const bool bStraight = FMath::Abs(K) < 1e-9;
	if (bStraight && State.Piece.bAllowGantry && GantryEvery > 0 && ((State.Index % GantryEvery) + GantryEvery) % GantryEvery == GantryEvery - 1)
	{
		AddAlong(Segment, K, L * 0.5, 0.f, 0.f, RoadZ, 0.f, GantryMesh, nullptr, 0, FVector(RoadHalfWidth / 1000.f, RoadHalfWidth / 1000.f, 1.f));
	}
	if (State.Piece.bNoBuildings)
	{
		return;
	}
	// ビル: 道路の両側。窓の光の色は区画ごとに変える。曲がりの内側は道にかぶるので置かない
	FRandomStream Rand(Seed * 7919 + static_cast<int32>(State.Index));
	const int32 NumWindows = WindowMaterials.Num();
	UMaterialInterface* Window = NumWindows > 0 ? WindowMaterials[((State.Index % NumWindows) + NumWindows) % NumWindows].Get() : nullptr;
	const bool bSharp = FMath::Abs(K * L) > FMath::DegreesToRadians(10.0);
	for (const float Side : { -1.f, 1.f })
	{
		if (bSharp && Side * K > 0.0)
		{
			continue;
		}
		for (int32 b = 0; b < BuildingsPerSide; ++b)
		{
			const float W = Rand.FRandRange(BuildingWidthRange.X, BuildingWidthRange.Y);
			const float D = Rand.FRandRange(BuildingWidthRange.X, BuildingWidthRange.Y);
			const float H = Rand.FRandRange(BuildingHeightRange.X, BuildingHeightRange.Y);
			const float Dist = Rand.FRandRange(BuildingDistanceRange.X, BuildingDistanceRange.Y) + W * 0.5f;
			const double U = L * 0.5 + Rand.FRandRange(-L * 0.4f, L * 0.4f);
			AddAlong(Segment, K, U, 0.f, Side * Dist, RoadZ - 300.f, 0.f, BuildingMesh, Window, 1, FVector(D / 100.f, W / 100.f, H / 100.f));
		}
	}
}

// ---------- 開始と毎フレーム ----------

void AScrollingScenery::BeginPlay()
{
	Super::BeginPlay();

	BaseTransform = GetActorTransform();
	StartTime = GetWorld()->GetTimeSeconds();
	Distance = 0.0;
	FilteredAcceleration = 0.f;
	PlanRand.Initialize(Seed);

	// 最初に見えている所はまっすぐな道にする
	Plan.Reset();
	FRoadPiece FirstStraight;
	FirstStraight.SpeedKmh = CruiseSpeedKmh.X;
	for (int32 i = 0; i < SegmentCount + 2; ++i)
	{
		Plan.Add(FirstStraight);
	}
	CurrentSpeed = ToCmPerSec(FirstStraight.SpeedKmh);
	const int64 First = -static_cast<int64>(SegmentCount - SegmentsAhead);
	NextIndex = First;
	NextStartPos = FVector2D(static_cast<double>(First) * SegmentLength, 0.0);
	NextStartYaw = 0.0;

	for (int32 i = 0; i < SegmentCount; ++i)
	{
		USceneComponent* Segment = NewObject<USceneComponent>(this, *FString::Printf(TEXT("Segment%02d"), i));
		Segment->SetMobility(EComponentMobility::Movable);
		Segment->SetupAttachment(GetRootComponent());
		Segment->RegisterComponent();
		Segments.Add(Segment);
		States.AddDefaulted();
		BuildSegment(i);
	}

	if (RoadLoopSound)
	{
		RoadAudio = UGameplayStatics::SpawnSound2D(this, RoadLoopSound, RoadLoopVolume, 1.f, 0.f, nullptr, false, false);
	}
}

void AScrollingScenery::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (Segments.Num() == 0)
	{
		return;
	}

	// 速さ: 先のカーブに入る時点でその速さになるよう早めにブレーキをかけ、過ぎたら加速する
	const float Target = ComputeTargetSpeed();
	const float PrevSpeed = CurrentSpeed;
	CurrentSpeed = Target > CurrentSpeed
		? FMath::Min(Target, CurrentSpeed + Acceleration * DeltaSeconds)
		: FMath::Max(Target, CurrentSpeed - Deceleration * DeltaSeconds);
	if (DeltaSeconds > 0.f)
	{
		// 追跡車の動きに使う加速度は、急に変わらないよう 0.3 秒ほどでならす
		const float Raw = (CurrentSpeed - PrevSpeed) / DeltaSeconds;
		FilteredAcceleration = FMath::Lerp(FilteredAcceleration, Raw, FMath::Clamp(DeltaSeconds / 0.3f, 0.f, 1.f));
	}
	Distance += CurrentSpeed * DeltaSeconds;

	// 通り過ぎた区画(一番古いもの)を、車の前へ付け替える
	const int64 VanIndex = FMath::FloorToInt64(Distance / SegmentLength);
	while (NextIndex <= VanIndex + SegmentsAhead)
	{
		int32 OldestSlot = 0;
		for (int32 i = 1; i < States.Num(); ++i)
		{
			if (States[i].Index < States[OldestSlot].Index)
			{
				OldestSlot = i;
			}
		}
		BuildSegment(OldestSlot);
	}

	// 車の位置と向き(後ろ向きに乗っているので 180° 反対を見る)
	FVector2D VanPos;
	double VanYaw = 0.0;
	PoseAt(Distance, VanPos, VanYaw);
	const FTransform VanPose(FRotator(0.0, FMath::RadiansToDegrees(VanYaw) + 180.0, 0.0), FVector(VanPos.X, VanPos.Y, 0.0));

	// 乗っている車の蛇行: 車が横に Y だけずれ、進む向きが傾いたぶん、景色を逆にずらして回す(設計書 23章)
	FTransform Sway = FTransform::Identity;
	if (SwayAmplitude > 0.f)
	{
		const float Omega = 2.f * PI / SwayPeriod;
		const float T = static_cast<float>(GetWorld()->GetTimeSeconds() - StartTime);
		// 振れ幅は速さに比例させる(遅いときに向きが大きく振れないように)
		const float SwayFullSpeed = ToCmPerSec(CruiseSpeedKmh.X);
		const float Amplitude = SwayFullSpeed > 0.f ? SwayAmplitude * FMath::Clamp(CurrentSpeed / SwayFullSpeed, 0.f, 1.f) : 0.f;
		const float SwayY = Amplitude * FMath::Sin(Omega * T);
		// 横の速さ ÷ 前へ進む速さ = 向きの傾き(ラジアン)
		const float SwayYawRad = CurrentSpeed > 1.f ? -Amplitude * Omega * FMath::Cos(Omega * T) / CurrentSpeed : 0.f;
		const FRotator WorldYaw(0.f, -FMath::RadiansToDegrees(FMath::Clamp(SwayYawRad, -0.2f, 0.2f)) * SwayYawScale, 0.f);
		Sway = FTransform(WorldYaw, WorldYaw.RotateVector(FVector(0.f, -SwayY, 0.f)));
	}
	SetActorTransform(VanPose.Inverse() * Sway * BaseTransform);

	// 走行音の音程を速さに合わせる(止まりかけで低く、最高速で高く)
	const float TopSpeed = ToCmPerSec(CruiseSpeedKmh.Y);
	if (RoadAudio && TopSpeed > 0.f)
	{
		RoadAudio->SetPitchMultiplier(FMath::Lerp(0.6f, 1.2f, FMath::Clamp(CurrentSpeed / TopSpeed, 0.f, 1.f)));
	}
}

float AScrollingScenery::ComputeTargetSpeed()
{
	// 先の予定が見る距離に足りなければ足しておく
	while (Plan.Num() * SegmentLength < LookAheadDistance)
	{
		PlanMore();
	}
	const float Decel = FMath::Max(Deceleration, 1.f);
	float Target = TNumericLimits<float>::Max();
	auto Consider = [&](double Start, const FRoadPiece& Piece)
	{
		const float V = ToCmPerSec(Piece.SpeedKmh);
		if (Start + SegmentLength <= Distance)
		{
			return;   // 通り過ぎた区画
		}
		if (Start <= Distance)
		{
			Target = FMath::Min(Target, V);   // 今いる区画
			return;
		}
		// その区画の始まりまでに V へ落とせる、今の上限の速さ
		const double D = Start - Distance;
		if (D <= LookAheadDistance)
		{
			Target = FMath::Min(Target, static_cast<float>(FMath::Sqrt(V * V + 2.0 * Decel * D)));
		}
	};
	for (const FRoadSegmentState& State : States)
	{
		Consider(static_cast<double>(State.Index) * SegmentLength, State.Piece);
	}
	for (int32 i = 0; i < Plan.Num(); ++i)
	{
		Consider(static_cast<double>(NextIndex + i) * SegmentLength, Plan[i]);
	}
	return Target == TNumericLimits<float>::Max() ? CurrentSpeed : Target;
}
