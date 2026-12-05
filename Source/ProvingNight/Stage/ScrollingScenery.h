#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "ScrollingScenery.generated.h"

class UStaticMesh;
class UMaterialInterface;
class UAudioComponent;
class USoundBase;

/**
 * テストステージ「追跡戦」(設計書 23章)の流れる背景。夜の高速道路を区画に分けて並べ、+X 方向へ一定の速さで流す。
 * プレイヤーとワゴン車は止まったまま、背景だけが動く(カメラは動かさない。設計書 3章の酔い対策)。
 * 速さは一定で、加速・減速・カーブ・揺れはない。遠くへ流れ切った区画は車の後ろ(見えない所)へ戻して使い回す
 */
UCLASS()
class PROVINGNIGHT_API AScrollingScenery : public AActor
{
	GENERATED_BODY()

public:
	AScrollingScenery();

	virtual void Tick(float DeltaSeconds) override;

protected:
	virtual void BeginPlay() override;

	/** 流れる速さ(cm/秒)。酔うときは下げる。0 で止まる */
	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "0"))
	float Speed = 2500.f;

	/** 乗っている車の蛇行の振れ幅(cm)。景色を左右にずらして表す。0 で蛇行なし */
	UPROPERTY(EditAnywhere, Category = "Scenery|Sway", meta = (ClampMin = "0"))
	float SwayAmplitude = 200.f;

	/** 蛇行の周期(秒) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Sway", meta = (ClampMin = "1"))
	float SwayPeriod = 8.f;

	/** 蛇行で進む向きが変わる分だけ景色を回す割合。1 で実際の車と同じ、0 で回さない(回転は酔いやすい) */
	UPROPERTY(EditAnywhere, Category = "Scenery|Sway", meta = (ClampMin = "0", ClampMax = "1"))
	float SwayYawScale = 1.f;

	/** 1区画の長さ(cm)と区画の数。車の後ろに置く区画の数 */
	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "100"))
	float SegmentLength = 2400.f;

	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "3"))
	int32 SegmentCount = 14;

	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "1"))
	int32 SegmentsBehind = 2;

	/** 路面の高さ(cm。ワゴン車の床が 0)と、道路の幅の半分(cm) */
	UPROPERTY(EditAnywhere, Category = "Scenery")
	float RoadZ = -60.f;

	UPROPERTY(EditAnywhere, Category = "Scenery", meta = (ClampMin = "100"))
	float RoadHalfWidth = 1000.f;

	/** 車線の境の破線の位置(道路の中心からの Y、cm) */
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

	/** 並べ方の乱数の種(同じ値なら毎回同じ街並み) */
	UPROPERTY(EditAnywhere, Category = "Scenery")
	int32 Seed = 6;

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

	/** ビルの窓の光の色(発光の材質)。区画ごとに順に使う */
	UPROPERTY(EditAnywhere, Category = "Scenery|Assets")
	TArray<TObjectPtr<UMaterialInterface>> WindowMaterials;

	/** 走行音(ループする音)と音量 */
	UPROPERTY(EditAnywhere, Category = "Scenery|Sound")
	TObjectPtr<USoundBase> RoadLoopSound;

	UPROPERTY(EditAnywhere, Category = "Scenery|Sound", meta = (ClampMin = "0", ClampMax = "1"))
	float RoadLoopVolume = 0.5f;

private:
	void BuildSegment(USceneComponent* Segment, int32 Index, FRandomStream& Rand);
	UStaticMeshComponent* AddPart(USceneComponent* Segment, UStaticMesh* Mesh, UMaterialInterface* Material, int32 MaterialSlot,
		const FVector& Location, const FRotator& Rotation, const FVector& Scale);

	UPROPERTY(Transient)
	TArray<TObjectPtr<USceneComponent>> Segments;

	UPROPERTY(Transient)
	TObjectPtr<UStaticMesh> CubeMesh;

	UPROPERTY(Transient)
	TObjectPtr<UAudioComponent> RoadAudio;

	/** 置いた位置(蛇行はここを基準にずらす) */
	FTransform BaseTransform;
	double StartTime = 0.0;
};
