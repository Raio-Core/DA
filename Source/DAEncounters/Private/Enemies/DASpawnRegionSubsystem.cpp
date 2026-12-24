// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DASpawnRegionSubsystem.h"
#include "DAEncounters.h"
#include "Enemies/DAEnemySpawnRegion.h"
#include "Engine/World.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "Performance/DAPerformanceSettings.h"

UDASpawnRegionSubsystem* UDASpawnRegionSubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDASpawnRegionSubsystem>() : nullptr;
}

bool UDASpawnRegionSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && Super::ShouldCreateSubsystem(Outer);
}

TStatId UDASpawnRegionSubsystem::GetStatId() const
{
	RETURN_QUICK_DECLARE_CYCLE_STAT(UDASpawnRegionSubsystem, STATGROUP_Tickables);
}

void UDASpawnRegionSubsystem::Register(ADAEnemySpawnRegion* Region)
{
	if (Region && !Regions.Contains(Region))
	{
		Regions.Add(Region);
		Views.AddDefaulted();
		SecondsToCheck = 0.f;
	}
}

void UDASpawnRegionSubsystem::Unregister(ADAEnemySpawnRegion* Region)
{
	const int32 Index = Regions.IndexOfByKey(Region);
	if (Index != INDEX_NONE)
	{
		Regions.RemoveAt(Index);
		Views.RemoveAt(Index);
	}
}

int32 UDASpawnRegionSubsystem::NumSpawned() const
{
	int32 Count = 0;
	for (const FDASpawnRegionView& View : Views)
	{
		Count += View.bSpawned ? 1 : 0;
	}
	return Count;
}

void UDASpawnRegionSubsystem::Tick(float DeltaTime)
{
	Super::Tick(DeltaTime);
	if (Regions.IsEmpty())
	{
		return;
	}
	SecondsToCheck -= DeltaTime;
	if (SecondsToCheck <= 0.f)
	{
		SecondsToCheck = FMath::Max(0.1f, GetDefault<UDAPerformanceSettings>()->Regions.CheckSeconds);
		UpdateRegions();
	}
	SpawnWaiting();
}

void UDASpawnRegionSubsystem::UpdateRegions()
{
	const UDAPerformanceSettings& Settings = *GetDefault<UDAPerformanceSettings>();
	TArray<FVector> Players;
	for (FConstPlayerControllerIterator It = GetWorld()->GetPlayerControllerIterator(); It; ++It)
	{
		if (const APawn* Pawn = It->IsValid() ? (*It)->GetPawn() : nullptr)
		{
			Players.Add(Pawn->GetActorLocation());
		}
	}

	// As far as an enemy moves or is sent to players.
	const double SightDistance = FMath::Max(Settings.Enemies.WakeDistance, Settings.Enemies.NetCullDistance);
	for (int32 Index = 0; Index < Regions.Num(); ++Index)
	{
		const ADAEnemySpawnRegion* Region = Regions[Index].Get();
		if (!Region)
		{
			continue;
		}
		FDASpawnRegionView& View = Views[Index];
		View.SpawnDistance = Region->bOverrideSpawnDistance ? Region->SpawnDistance : Settings.Regions.SpawnDistance;
		View.DespawnDelaySeconds = Region->bOverrideDespawnDelay ? Region->DespawnDelaySeconds : Settings.Regions.DespawnDelaySeconds;
		View.bAlwaysSpawned = Region->bAlwaysSpawned;
		View.PlayerDistance = TNumericLimits<double>::Max();
		for (const FVector& Player : Players)
		{
			// Height counts: a party's dungeon hangs in the sky above its gate.
			View.PlayerDistance = FMath::Min(View.PlayerDistance,
				FMath::Max(0.0, FVector::Dist(Player, Region->GetActorLocation()) - Region->Radius));
		}
		// Herds bolt and packs chase out of their region; never remove one in front of a player.
		View.bEnemyNearPlayer = View.bSpawned && View.PlayerDistance > View.SpawnDistance && Region->HasEnemyNear(Players, SightDistance);
	}

	TArray<bool> WasSpawned;
	WasSpawned.Reserve(Views.Num());
	for (const FDASpawnRegionView& View : Views)
	{
		WasSpawned.Add(View.bSpawned);
	}
	FDASpawnRegionRules::Update(Settings.Regions, FDAPerformanceRules::IsEnabled(), GetWorld()->GetTimeSeconds(), Views);
	for (int32 Index = 0; Index < Regions.Num(); ++Index)
	{
		ADAEnemySpawnRegion* Region = Regions[Index].Get();
		if (!Region || WasSpawned[Index] == Views[Index].bSpawned)
		{
			continue;
		}
		UE_LOG(LogDAEncounters, Verbose, TEXT("%s: %s"), *Region->GetName(), Views[Index].bSpawned ? TEXT("a player is near, filling") : TEXT("everyone left, emptying"));
		if (!Views[Index].bSpawned)
		{
			Region->DespawnEnemies();
		}
	}
}

void UDASpawnRegionSubsystem::SpawnWaiting()
{
	const FDARegionSpawnPerformance& Rules = GetDefault<UDAPerformanceSettings>()->Regions;
	const bool bAllAtOnce = !Rules.bSpawnOnApproach || !FDAPerformanceRules::IsEnabled();
	int32 Budget = bAllAtOnce ? MAX_int32 : FMath::Max(1, Rules.SpawnsPerFrame);
	while (Budget > 0)
	{
		// The region nearest a player first.
		int32 Best = INDEX_NONE;
		for (int32 Index = 0; Index < Regions.Num(); ++Index)
		{
			const ADAEnemySpawnRegion* Region = Views[Index].bSpawned ? Regions[Index].Get() : nullptr;
			if (Region && (Best == INDEX_NONE || Views[Index].PlayerDistance < Views[Best].PlayerDistance) && Region->HasVacancy())
			{
				Best = Index;
			}
		}
		ADAEnemySpawnRegion* Region = Best != INDEX_NONE ? Regions[Best].Get() : nullptr;
		if (!Region)
		{
			return;
		}
		Region->SpawnNextVacant();
		--Budget;
	}
}
