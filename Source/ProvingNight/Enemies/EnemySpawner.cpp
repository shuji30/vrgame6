#include "Enemies/EnemySpawner.h"
#include "Enemies/EnemyBase.h"
#include "Enemies/EnemyProjectile.h"
#include "Enemies/EnemyExplosion.h"
#include "ProvingNight.h"
#include "Engine/World.h"
#include "TimerManager.h"

AEnemySpawner::AEnemySpawner()
{
	ExplosionClass = AEnemyExplosion::StaticClass();
	PrimaryActorTick.bCanEverTick = false;
	SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Root")));
	ProjectileClass = AEnemyProjectile::StaticClass();
}

void AEnemySpawner::BeginPlay()
{
	Super::BeginPlay();
	for (int32 i = 0; i < InitialProjectilePool; ++i)
	{
		AcquireProjectile();
	}
	for (int32 i = 0; i < InitialExplosionPool; ++i)
	{
		AcquireExplosion();
	}
}

AEnemyExplosion* AEnemySpawner::AcquireExplosion()
{
	for (AEnemyExplosion* Explosion : ExplosionPool)
	{
		if (Explosion && !Explosion->IsPlaying())
		{
			return Explosion;
		}
	}
	if (!ExplosionClass)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEnemyExplosion* Explosion = GetWorld()->SpawnActor<AEnemyExplosion>(ExplosionClass, GetActorTransform(), Params);
	if (Explosion)
	{
		ExplosionPool.Add(Explosion);
	}
	return Explosion;
}

void AEnemySpawner::PlayExplosion(const FVector& Location, const FLinearColor& Color, float Scale)
{
	if (AEnemyExplosion* Explosion = AcquireExplosion())
	{
		Explosion->Play(Location, Color, Scale);
	}
}

void AEnemySpawner::SetDefeatListener(UObject* Listener, FName FunctionName)
{
	DefeatListener = Listener;
	DefeatFunctionName = FunctionName;
	for (AEnemyBase* Enemy : EnemyPool)
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(Listener, FunctionName);
		Enemy->OnDefeated.AddUnique(Delegate);
	}
}

FVector AEnemySpawner::ToWorld(float AngleDegrees, float Distance, float Height) const
{
	// スポナーの正面(X)から右回りに AngleDegrees、水平距離 Distance、床からの高さ Height
	const FVector Local = FRotator(0.f, AngleDegrees, 0.f).RotateVector(FVector(Distance, 0.f, 0.f)) + FVector(0.f, 0.f, Height);
	return GetActorTransform().TransformPosition(Local);
}

void AEnemySpawner::StartScene(const FStageSceneDefinition& Scene, AActor* Player)
{
	StopScene();
	CurrentScene = Scene;
	PlayerActor = Player;
	NextEntryIndex = 0;
	LastSpawnTime = GetWorld()->GetTimeSeconds();
	bSceneRunning = true;

	// 使う種類のプールを先に作っておく(戦闘中の生成を避ける)
	TSet<UClass*> Classes;
	for (const FEnemySpawnEntry& Entry : Scene.Entries)
	{
		if (Entry.EnemyClass && !Classes.Contains(Entry.EnemyClass.Get()))
		{
			Classes.Add(Entry.EnemyClass.Get());
			PrewarmPool(Entry.EnemyClass);
		}
	}

	GetWorldTimerManager().SetTimer(SpawnTimer, this, &AEnemySpawner::TickSpawn, SpawnCheckInterval, true);
	UE_LOG(LogProvingNight, Log, TEXT("Scene start: %s (%d entries)"), *Scene.DisplayName.ToString(), Scene.Entries.Num());
}

void AEnemySpawner::StopScene()
{
	bSceneRunning = false;
	GetWorldTimerManager().ClearTimer(SpawnTimer);
	for (AEnemyBase* Enemy : EnemyPool)
	{
		if (Enemy && Enemy->IsActive())
		{
			Enemy->DeactivateEnemy();
		}
	}
	for (AEnemyProjectile* Projectile : ProjectilePool)
	{
		if (Projectile)
		{
			Projectile->Deactivate();
		}
	}
}

int32 AEnemySpawner::GetActiveCount() const
{
	int32 Count = 0;
	for (const AEnemyBase* Enemy : EnemyPool)
	{
		Count += (Enemy && Enemy->IsActive()) ? 1 : 0;
	}
	return Count;
}

void AEnemySpawner::TickSpawn()
{
	if (!bSceneRunning)
	{
		return;
	}

	const double Now = GetWorld()->GetTimeSeconds();
	const int32 Active = GetActiveCount();

	if (CurrentScene.Entries.IsValidIndex(NextEntryIndex))
	{
		const FEnemySpawnEntry& Entry = CurrentScene.Entries[NextEntryIndex];
		if (Active < CurrentScene.MaxConcurrent && Now - LastSpawnTime >= Entry.Delay)
		{
			if (AEnemyBase* Enemy = AcquireEnemy(Entry.EnemyClass))
			{
				FEnemyActivation Activation;
				Activation.SpawnLocation = ToWorld(Entry.AngleDegrees, Entry.SpawnDistance, Entry.Height);
				Activation.HoldLocation = Entry.HoldDistance > 0.f
					? ToWorld(Entry.AngleDegrees, Entry.HoldDistance, Entry.Height)
					: Activation.SpawnLocation;
				Activation.Player = PlayerActor;
				Activation.Spawner = this;
				Enemy->ActivateEnemy(Activation);
			}
			else
			{
				UE_LOG(LogProvingNight, Warning, TEXT("Spawn entry %d has no enemy class"), NextEntryIndex);
			}
			++NextEntryIndex;
			LastSpawnTime = Now;
		}
		return;
	}

	// 全員出し終えて、場に誰もいなければシーンクリア
	if (Active == 0)
	{
		bSceneRunning = false;
		GetWorldTimerManager().ClearTimer(SpawnTimer);
		for (AEnemyProjectile* Projectile : ProjectilePool)
		{
			Projectile->Deactivate();
		}
		OnSceneCleared.Broadcast();
	}
}

AEnemyBase* AEnemySpawner::SpawnExtraEnemy(TSubclassOf<AEnemyBase> EnemyClass, float AngleDegrees, float SpawnDistance, float HoldDistance, float Height)
{
	AEnemyBase* Enemy = AcquireEnemy(EnemyClass);
	if (!Enemy)
	{
		return nullptr;
	}
	FEnemyActivation Activation;
	Activation.SpawnLocation = ToWorld(AngleDegrees, SpawnDistance, Height);
	Activation.HoldLocation = HoldDistance > 0.f ? ToWorld(AngleDegrees, HoldDistance, Height) : Activation.SpawnLocation;
	Activation.Player = PlayerActor;
	Activation.Spawner = this;
	Enemy->ActivateEnemy(Activation);
	return Enemy;
}

void AEnemySpawner::DestroyOtherEnemies(AEnemyBase* Except)
{
	for (AEnemyBase* Enemy : EnemyPool)
	{
		if (Enemy && Enemy != Except && Enemy->IsActive())
		{
			PlayExplosion(Enemy->GetActorLocation(), FLinearColor(0.25f, 0.27f, 0.3f), 1.3f);
			Enemy->DeactivateEnemy();
		}
	}
	for (AEnemyProjectile* Projectile : ProjectilePool)
	{
		if (Projectile)
		{
			Projectile->Deactivate();
		}
	}
}

void AEnemySpawner::PrewarmPool(TSubclassOf<AEnemyBase> EnemyClass)
{
	int32 Existing = 0;
	for (const AEnemyBase* Enemy : EnemyPool)
	{
		Existing += (Enemy && Enemy->GetClass() == EnemyClass.Get()) ? 1 : 0;
	}
	for (int32 i = Existing; i < InitialEnemyPoolPerClass; ++i)
	{
		SpawnPooledEnemy(EnemyClass);
	}
}

AEnemyBase* AEnemySpawner::AcquireEnemy(TSubclassOf<AEnemyBase> EnemyClass)
{
	if (!EnemyClass)
	{
		return nullptr;
	}
	for (AEnemyBase* Enemy : EnemyPool)
	{
		// 場に出ていないもの(プールにいるもの)を使う
		if (Enemy && !Enemy->IsActive() && Enemy->GetClass() == EnemyClass.Get())
		{
			return Enemy;
		}
	}
	return SpawnPooledEnemy(EnemyClass);
}

AEnemyBase* AEnemySpawner::SpawnPooledEnemy(TSubclassOf<AEnemyBase> EnemyClass)
{
	if (!EnemyClass)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEnemyBase* Enemy = GetWorld()->SpawnActor<AEnemyBase>(EnemyClass, GetActorTransform(), Params);
	if (!Enemy)
	{
		return nullptr;
	}
	Enemy->OnDeactivated.AddDynamic(this, &AEnemySpawner::HandleEnemyDeactivated);
	if (UObject* Listener = DefeatListener.Get())
	{
		FScriptDelegate Delegate;
		Delegate.BindUFunction(Listener, DefeatFunctionName);
		Enemy->OnDefeated.AddUnique(Delegate);
	}
	EnemyPool.Add(Enemy);
	return Enemy;
}

void AEnemySpawner::HandleEnemyDeactivated(AEnemyBase* Enemy)
{
	// 残数はタイマーで見ているので、ここでは記録だけ
	UE_LOG(LogProvingNight, Verbose, TEXT("Enemy deactivated: %s (active %d)"), *GetNameSafe(Enemy), GetActiveCount());
}

AEnemyProjectile* AEnemySpawner::AcquireProjectile()
{
	for (AEnemyProjectile* Projectile : ProjectilePool)
	{
		if (Projectile && !Projectile->IsActive())
		{
			return Projectile;
		}
	}
	if (!ProjectileClass)
	{
		return nullptr;
	}
	FActorSpawnParameters Params;
	Params.Owner = this;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AEnemyProjectile* Projectile = GetWorld()->SpawnActor<AEnemyProjectile>(ProjectileClass, GetActorTransform(), Params);
	if (Projectile)
	{
		ProjectilePool.Add(Projectile);
	}
	return Projectile;
}

void AEnemySpawner::FireProjectile(const FVector& Start, const FVector& Direction, float Speed, float Damage)
{
	if (AEnemyProjectile* Projectile = AcquireProjectile())
	{
		Projectile->Launch(Start, Direction, Speed, Damage);
	}
}
