#include "Weapons/Missile.h"
#include "Core/Damageable.h"
#include "Enemies/EnemyBase.h"
#include "Enemies/EnemySpawner.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AMissile::AMissile()
{
	// 飛んでいる間だけ Tick で動かす(速いので、毎フレーム線で当たりを調べる)
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderFinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereFinder(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> MatFinder(TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	static ConstructorHelpers::FObjectFinder<UMaterialInterface> GlowFinder(TEXT("/Game/Weapons/Materials/M_Tracer.M_Tracer"));
	if (GlowFinder.Succeeded())
	{
		FlameMaterial = GlowFinder.Object;
	}

	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	// 胴体: 太さ 3cm、長さ 22cm。X が進む向き
	Body = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(Root);
	Body->SetStaticMesh(CylinderFinder.Object);
	Body->SetMaterial(0, MatFinder.Object);
	Body->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	Body->SetRelativeScale3D(FVector(0.03f, 0.03f, 0.22f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->CastShadow = false;

	Flame = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Flame"));
	Flame->SetupAttachment(Root);
	Flame->SetStaticMesh(SphereFinder.Object);
	Flame->SetMaterial(0, MatFinder.Object);
	Flame->SetRelativeLocation(FVector(-14.f, 0.f, 0.f));
	Flame->SetRelativeScale3D(FVector(0.12f, 0.05f, 0.05f));
	Flame->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Flame->CastShadow = false;
}

void AMissile::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* BodyMid = Body->CreateAndSetMaterialInstanceDynamic(0))
	{
		BodyMid->SetVectorParameterValue(TEXT("Color"), BodyColor);
	}
	if (FlameMaterial)
	{
		Flame->SetMaterial(0, FlameMaterial);
	}
	FlameMid = Flame->CreateAndSetMaterialInstanceDynamic(0);
	if (FlameMid)
	{
		FlameMid->SetVectorParameterValue(TEXT("Color"), FlameColor);
	}
	Deactivate();
}

void AMissile::Launch(const FVector& Start, const FVector& InDirection, float InDamage, float InRadius, AActor* Causer)
{
	Direction = InDirection.GetSafeNormal();
	Damage = InDamage;
	Radius = InRadius;
	DamageCauser = Causer;
	LaunchTime = GetWorld()->GetTimeSeconds();
	bFlying = true;
	SetActorLocationAndRotation(Start, Direction.Rotation());
	SetActorHiddenInGame(false);
	SetActorTickEnabled(true);
}

void AMissile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (!bFlying)
	{
		SetActorTickEnabled(false);
		return;
	}
	const float Age = static_cast<float>(GetWorld()->GetTimeSeconds() - LaunchTime);
	const FVector From = GetActorLocation();
	if (Age >= LifeTime)
	{
		Explode(From);
		return;
	}
	// 飛び出してから最高速まで加速する(経過時間で計算)
	const float Speed = FMath::Lerp(LaunchSpeed, MaxSpeed, FMath::Clamp(Age / AccelerationTime, 0.f, 1.f));
	const FVector To = From + Direction * Speed * DeltaSeconds;

	// 銃の弾と同じ射線のチャンネルで当たりを調べる。撃った銃と持ち主(プレイヤー)には当たらない
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MissileTrace), false, this);
	if (DamageCauser)
	{
		Params.AddIgnoredActor(DamageCauser);
		Params.AddIgnoredActor(DamageCauser->GetOwner());
	}
	FHitResult Hit;
	if (GetWorld()->LineTraceSingleByChannel(Hit, From, To, ECC_Visibility, Params))
	{
		Explode(Hit.ImpactPoint);
		return;
	}
	SetActorLocation(To);
}

void AMissile::Explode(const FVector& Location)
{
	// 半径の中の敵(出ているもの)にダメージ。マップ移動の的などを誤って撃たないよう、敵だけにする
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(MissileBlast), false, this);
	GetWorld()->OverlapMultiByChannel(Overlaps, Location, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(Radius), Params);
	TSet<AActor*> Damaged;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AEnemyBase* Enemy = Cast<AEnemyBase>(Overlap.GetActor());
		if (!Enemy || !Enemy->IsActive() || Damaged.Contains(Enemy))
		{
			continue;
		}
		Damaged.Add(Enemy);
		FShotHitInfo Info;
		Info.Damage = Damage;
		Info.HitLocation = Location;
		Info.ShotDirection = Direction;
		Info.HitComponent = Overlap.GetComponent();
		Info.DamageCauser = DamageCauser;
		IDamageable::Execute_ReceiveShot(Enemy, Info);
	}

	// 爆発の演出は敵の撃破と同じもの(使い回し)
	for (TActorIterator<AEnemySpawner> It(GetWorld()); It; ++It)
	{
		It->PlayExplosion(Location, ExplosionColor, ExplosionScale);
		break;
	}
	if (ExplosionSound)
	{
		UGameplayStatics::PlaySoundAtLocation(this, ExplosionSound, Location, ExplosionVolume);
	}
	Deactivate();
}

void AMissile::Deactivate()
{
	bFlying = false;
	SetActorHiddenInGame(true);
	SetActorTickEnabled(false);
}
