// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Enemies/DASpawnRegionRules.h"
#include "Subsystems/WorldSubsystem.h"
#include "DASpawnRegionSubsystem.generated.h"

class ADAEnemySpawnRegion;

/**
 * Fills enemy regions when a player comes near and empties them once everyone has left, a few enemies a frame, so the
 * world does not create every enemy on the map as it starts. Settings: Project Settings > DarkAge Performance > Enemy
 * Regions, and Spawn > On Approach on each region. Regions register on the server only, so on clients this does nothing.
 */
UCLASS()
class DAENCOUNTERS_API UDASpawnRegionSubsystem : public UTickableWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDASpawnRegionSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void Tick(float DeltaTime) override;
	virtual TStatId GetStatId() const override;

	void Register(ADAEnemySpawnRegion* Region);
	void Unregister(ADAEnemySpawnRegion* Region);

	int32 NumRegions() const { return Regions.Num(); }
	/** Regions that have their enemies in the world, or are getting them. */
	int32 NumSpawned() const;

private:
	void UpdateRegions();
	void SpawnWaiting();

	/** The same length and order as Views. */
	TArray<TWeakObjectPtr<ADAEnemySpawnRegion>> Regions;
	TArray<FDASpawnRegionView> Views;
	float SecondsToCheck = 0.f;
};
