// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

struct FDARegionSpawnPerformance;

/** What deciding about one enemy region takes. */
struct DAENCOUNTERS_API FDASpawnRegionView
{
	/** From the region's edge to the nearest player: 0 inside it, the largest double with no player at all. */
	double PlayerDistance = TNumericLimits<double>::Max();
	float SpawnDistance = 25000.f;
	float DespawnDelaySeconds = 30.f;
	bool bAlwaysSpawned = false;
	/** One of its living enemies is in some player's sight, wherever the region itself is. */
	bool bEnemyNearPlayer = false;

	/** Kept from one update to the next. */
	bool bSpawned = false;
	double LastNeededTime = 0.0;
};

/** Which enemy regions are spawned (Project Settings > DarkAge Performance > Enemy Regions). Plain data, so it can be tested without a world. */
struct DAENCOUNTERS_API FDASpawnRegionRules
{
	/** Sets bSpawned and LastNeededTime on every region. bEnabled false = all of them are spawned. */
	static void Update(const FDARegionSpawnPerformance& Rules, bool bEnabled, double Now, TArrayView<FDASpawnRegionView> Regions);
};
