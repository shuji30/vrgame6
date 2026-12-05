#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScrollingScenery.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UAudioComponent;
class USoundBase;

/** 道路の区画の種類(設計書 23章) */
enum class ERoadPieceType : uint8
{
	Normal,
	/** 直進する交差点(横道が直角に交わる) */
	Intersection,
	/** 交差点で 90° 曲がる */
	TurnIntersection,
};

/** 1区画分の道の形 */
struct FRoadPiece
{
	/** 1cm 進むごとに向きが変わる量(ラジアン)。正で +Y(区画の右)へ曲がる */
	double Curvature = 0.0;
	ERoadPieceType Type = ERoadPieceType::Normal;
	bool bNoBuildings = false;
	bool bAllowGantry = true;
	/** この区画を走る速さ(km/h)。カーブでは低く、直線では直線ごとに乱数で決める */
	float SpeedKmh = 100.f;
};

/** 置いてある区画の状態 */
struct FRoadSegmentState
{
	int64 Index = 0;
	/** 通り道の座標での区画の始まりの位置と向き(ラジアン) */
	FVector2D StartPos = FVector2D::ZeroVector;
	double StartYaw = 0.0;
	FRoadPiece Piece;
};

/**
 * テストステージ「追跡戦」(設計書 23章)の流れる背景。夜の道路を 24m の区画に分けて通り道に沿って並べ、
 * 乗っている車がその上を進むぶん、背景のほうを逆に動かす(カメラとワゴン車は動かさない)。
 * 道には直線、カーブ、S字、曲がり角、交差点があり、交差点では時々曲がる(曲がる前に減速する)。
 * 通り過ぎて見えなくなった区画は、先(プレイヤーの背中側)へ付け替えて使い回す
 */
UCLASS()
class PROVINGNIGHT_API AScrollingScenery : public AActor
{
	GENERATED_BODY()

public:
	AScrollingScenery();

	virtual void Tick(float DeltaSeconds) override;

	/**
	 * 車の後ろ DistanceBehind(cm)の道路上で、中心から Lateral(cm、プレイヤーから見て右が正)ずれた点のワールド位置と、
	 * 道路に沿ってプレイヤーから遠ざかる向き(Yaw、度)を返す。追跡車が道路に沿って走るために使う
	 */
	void GetRoadPoint(float DistanceBehind, float Lateral, FVector& OutLocation, float& OutYawDegrees) const;

	/** 乗っている車の今の加速度(cm/秒²、ならしたもの)。追跡車がブレーキで詰め、加速で離されるのに使う */
	float GetVanAcceleration() const { return FilteredAcceleration; }

	/** 乗っている車の今の速さ(km/h) */
	float GetSpeedKmh() const { return CurrentSpeed * 3600.f / 100000.f; }

protected:
	virtual void BeginPlay() override;

	/** 全体の速さの倍率。酔うときは下げる。0 で止まる */
	UPROPERTY(EditAnywhere, Category = "Scenery|Speed", meta = (ClampMin = "0", ClampMax = "2"))
	float SpeedScale = 1.f;

	/** 直線の速さ(km/h、最小・最大)。直線が始まるたびにこの間で決める */
	UPROPERTY(EditAnywhere, Category = "Scenery|Speed")
	FVector2D CruiseSpeedKmh = FVector2D(100.f, 160.f);

	/** カーブの速さ(km/h): ゆるいカーブ、S字、曲がり角、交差点の右左折 */
	UPROPERTY(EditAnywhere, Category = "Scenery|Speed", meta = (ClampMin = "5"))
	float GentleCurveSpeedKmh = 60.f;

	UPROPERTY(EditAnywhere, Category = "Scenery|Speed", meta = (ClampMin = "5"))
	float SCurveSpeedKmh = 60.f;

	UPROPERTY(EditAnywhere, Category = "Scenery|Speed", meta = (ClampMin = "5"))
	float CornerSpeedKmh = 50.f;

	UPROPERTY(EditAnywhere, Category = "Scenery|Speed", meta = (ClampMin = "5"))
	float TurnSpeedKmh = 40.f;

	/** 加速と減速の強さ(cm/秒²) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Speed", meta = (ClampMin = "10"))
	float Acceleration = 600.f;

	UPROPERTY(EditAnywhere, Category = "Scenery|Speed", meta = (ClampMin = "10"))
	float Deceleration = 900.f;

	/** ブレーキのために先を見る距離(cm) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Speed", meta = (ClampMin = "1000"))
	float LookAheadDistance = 20000.f;

	/** 1区画の長さ(cm)と区画の数 */
	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "100"))
	float SegmentLength = 2400.f;

	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "6"))
	int32 SegmentCount = 18;

	/** 車の前(プレイヤーの背中側)に置いておく区画の数。曲がる前の減速の判断にも使う */
	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "1"))
	int32 SegmentsAhead = 4;

	/** 路面の高さ(cm。ワゴン車の床が 0)と、道路の幅の半分(cm) */
	UPROPERTY(EditAnywhere, Category = "Scenery")
	float RoadZ = -60.f;

	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "100"))
	float RoadHalfWidth = 1000.f;

	/** 車線の境の破線の位置(道路の中心からの距離、cm) */
	UPROPERTY(EditAnywhere, Category = "Scenery")
	TArray<float> LaneLineOffsets = { -330.f, 330.f };

	/** 標識の門を置く間隔(区画の数) */
	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "1"))
	int32 GantryEvery = 5;

	/** 片側に並べるビルの数と、ビルの大きさ(cm)の幅 */
	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "0"))
	int32 BuildingsPerSide = 2;

	UPROPERTY(EditAnywhere, Category = "Scenery")
	FVector2D BuildingWidthRange = FVector2D(800.f, 1800.f);

	UPROPERTY(EditAnywhere, Category = "Scenery")
	FVector2D BuildingHeightRange = FVector2D(1500.f, 7000.f);

	/** ビルを置く道路の中心からの距離(cm)の幅 */
	UPROPERTY(EditAnywhere, Category = "Scenery")
	FVector2D BuildingDistanceRange = FVector2D(1900.f, 4500.f);

	/** 道の形とビルの並びの乱数の種(同じ値なら毎回同じ道) */
	UPROPERTY(EditAnywhere, Category = "Scenery")
	int32 Seed = 6;

	// --- 曲がる道(設計書 23章) ---

	/** false なら直線だけ、一定の速さ(酔うとき用) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Turns")
	bool bEnableTurns = true;

	/** 直線が続く区画の数(最小・最大) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Turns")
	FIntPoint StraightRun = FIntPoint(6, 12);

	/** ゆるいカーブで曲がる角度(度、4区画で) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Turns", meta = (ClampMin = "0", ClampMax = "90"))
	float GentleCurveDegrees = 24.f;

	/** S字の1区画あたりの角度(度。3区画ずつ逆に曲がる) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Turns", meta = (ClampMin = "0", ClampMax = "30"))
	float SCurveDegreesPerSegment = 8.f;

	/** 曲がり角(交差点ではない大きな曲がり)の角度(度)と区画の数 */
	UPROPERTY(EditAnywhere, Category = "Scenery|Turns", meta = (ClampMin = "0", ClampMax = "120"))
	float CornerDegrees = 90.f;

	UPROPERTY(EditAnywhere, Category = "Scenery|Turns", meta = (ClampMin = "1"))
	int32 CornerSegments = 5;

	/** 種類ごとの出やすさ: ゆるいカーブ、S字、曲がり角、直進の交差点、曲がる交差点 */
	UPROPERTY(EditAnywhere, Category = "Scenery|Turns")
	TArray<float> PieceWeights = { 0.25f, 0.15f, 0.15f, 0.2f, 0.25f };

	/** 横道の幅の半分と、交差点から横へ伸ばす長さ(cm) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Turns", meta = (ClampMin = "100"))
	float CrossRoadHalfWidth = 800.f;

	UPROPERTY(EditAnywhere, Category = "Scenery|Turns", meta = (ClampMin = "100"))
	float CrossRoadLength = 6000.f;

	// --- 乗っている車の蛇行 ---

	/** 蛇行の振れ幅(cm)。景色を左右にずらして表す。0 で蛇行なし */
	UPROPERTY(EditAnywhere, Category = "Scenery|Sway", meta = (ClampMin = "0"))
	float SwayAmplitude = 200.f;

	/** 蛇行の周期(秒) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Sway", meta = (ClampMin = "1"))
	float SwayPeriod = 8.f;

	/** 蛇行で進む向きが変わる分だけ景色を回す割合。1 で実際の車と同じ、0 で回さない(回転は酔いやすい) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Sway", meta = (ClampMin = "0", ClampMax = "1"))
	float SwayYawScale = 1.f;

	// --- 見た目と音 ---

	UPROPERTY(EditAnywhere, Category = "Scenery|Assets")
	TObjectPtr<UStaticMesh> StreetLightMesh;

	UPROPERTY(EditAnywhere, Category = "Scenery|Assets")
	TObjectPtr<UStaticMesh> GantryMesh;

	UPROPERTY(EditAnywhere, Category = "Scenery|Assets")
	TObjectPtr<UStaticMesh> BuildingMesh;

	UPROPERTY(EditAnywhere, Category = "Scenery|Assets")
	TObjectPtr<UMaterialInterface> RoadMaterial;

	UPROPERTY(EditAnywhere, Category = "Scenery|Assets")
	TObjectPtr<UMaterialInterface> RailMaterial;

	/** 車線の線(発光)と、路肩の線(発光) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Assets")
	TObjectPtr<UMaterialInterface> LaneLineMaterial;

	UPROPERTY(EditAnywhere, Category = "Scenery|Assets")
	TObjectPtr<UMaterialInterface> EdgeLineMaterial;

	/** 信号の光(発光)。未設定なら路肩の線と同じ */
	UPROPERTY(EditAnywhere, Category = "Scenery|Assets")
	TObjectPtr<UMaterialInterface> SignalMaterial;

	/** ビルの窓の光の色(発光の材質)。区画ごとに順に使う */
	UPROPERTY(EditAnywhere, Category = "Scenery|Assets")
	TArray<TObjectPtr<UMaterialInterface>> WindowMaterials;

	/** 走行音(ループする音)と音量。速さに合わせて音程を変える */
	UPROPERTY(EditAnywhere, Category = "Scenery|Sound")
	TObjectPtr<USoundBase> RoadLoopSound;

	UPROPERTY(EditAnywhere, Category = "Scenery|Sound", meta = (ClampMin = "0", ClampMax = "1"))
	float RoadLoopVolume = 0.5f;

private:
	/** 次の区画の形を決める(予定が空なら乱数で足す) */
	FRoadPiece NextPiece();
	void PlanMore();

	/** 区画を作る(古い部品は消して作り直す) */
	void BuildSegment(int32 Slot);

	/** 区画の中で、始まりから U(cm)進んだ所の位置(区画の座標)と向き(ラジアン) */
	static void PoseInPiece(double Curvature, double U, FVector2D& OutPos, double& OutYaw);

	/** 通り道の座標で、道のり S(cm)の所の位置と向き */
	void PoseAt(double S, FVector2D& OutPos, double& OutYaw) const;

	/** 区画の座標で、道のり U の所から(前 Forward、横 Right)ずらした位置に部品を置く */
	UStaticMeshComponent* AddAlong(USceneComponent* Segment, double Curvature, double U, float Forward, float Right, float Z,
		float YawOffset, UStaticMesh* Mesh, UMaterialInterface* Material, int32 MaterialSlot, const FVector& Scale);

	UStaticMeshComponent* AddPart(USceneComponent* Segment, UStaticMesh* Mesh, UMaterialInterface* Material, int32 MaterialSlot,
		const FVector& Location, const FRotator& Rotation, const FVector& Scale);

	void BuildRoadSlices(USceneComponent* Segment, const FRoadSegmentState& State, bool bRails, bool bLaneLines);
	void BuildIntersection(USceneComponent* Segment, const FRoadSegmentState& State);
	void BuildTurnIntersection(USceneComponent* Segment, const FRoadSegmentState& State);
	void AddSignalPole(USceneComponent* Segment, const FVector2D& Pos);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Segments;

	TArray<FRoadSegmentState> States;
	TArray<FRoadPiece> Plan;
	FRandomStream PlanRand;

	/** 次に作る区画の番号と、始まりの位置・向き */
	int64 NextIndex = 0;
	FVector2D NextStartPos = FVector2D::ZeroVector;
	double NextStartYaw = 0.0;

	/** km/h を cm/秒 に直し、全体の倍率をかける */
	float ToCmPerSec(float Kmh) const { return Kmh * (100000.f / 3600.f) * SpeedScale; }

	/** 先の区画の速さとブレーキの距離から、今出してよい速さ(cm/秒)を求める */
	float ComputeTargetSpeed();

	/** 車の道のり(cm)と今の速さ、ならした加速度 */
	double Distance = 0.0;
	float CurrentSpeed = 0.f;
	float FilteredAcceleration = 0.f;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RoadAudio;

	/** 置いた位置(動きはここを基準にする) */
	FTransform BaseTransform;
	double StartTime = 0.0;
};
