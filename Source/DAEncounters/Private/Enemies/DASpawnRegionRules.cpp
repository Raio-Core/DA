// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Enemies/DASpawnRegionRules.h"
#include "Performance/DAPerformanceSettings.h"

void FDASpawnRegionRules::Update(const FDARegionSpawnPerformance& Rules, bool bEnabled, double Now, TArrayView<FDASpawnRegionView> Regions)
{
	if (!bEnabled || !Rules.bSpawnOnApproach)
	{
		for (FDASpawnRegionView& Region : Regions)
		{
			Region.bSpawned = true;
			Region.LastNeededTime = Now;
		}
		return;
	}

	int32 NumSpawned = 0; // Without the always-spawned ones.
	TArray<int32> Waiting;
	TArray<int32> Lingering;
	for (int32 Index = 0; Index < Regions.Num(); ++Index)
	{
		FDASpawnRegionView& Region = Regions[Index];
		if (Region.bAlwaysSpawned)
		{
			Region.bSpawned = true;
			Region.LastNeededTime = Now;
		}
		else if (Region.PlayerDistance <= Region.SpawnDistance || (Region.bSpawned && Region.bEnemyNearPlayer))
		{
			Region.LastNeededTime = Now;
			if (Region.bSpawned)
			{
				++NumSpawned;
			}
			else
			{
				Waiting.Add(Index);
			}
		}
		else if (Region.bSpawned)
		{
			if (Now - Region.LastNeededTime >= Region.DespawnDelaySeconds)
			{
				Region.bSpawned = false;
			}
			else
			{
				++NumSpawned;
				Lingering.Add(Index);
			}
		}
	}

	const bool bLimited = Rules.MaxSpawnedRegions > 0;
	if (bLimited)
	{
		// Regions players have left make room, longest left first. One with players near it is never emptied for another.
		Lingering.Sort([&Regions](int32 A, int32 B) { return Regions[A].LastNeededTime < Regions[B].LastNeededTime; });
		int32 NumOver = NumSpawned + Waiting.Num() - Rules.MaxSpawnedRegions;
		for (const int32 Index : Lingering)
		{
			if (NumOver <= 0)
			{
				break;
			}
			Regions[Index].bSpawned = false;
			--NumSpawned;
			--NumOver;
		}
	}

	Waiting.Sort([&Regions](int32 A, int32 B) { return Regions[A].PlayerDistance < Regions[B].PlayerDistance; });
	for (const int32 Index : Waiting)
	{
		if (bLimited && NumSpawned >= Rules.MaxSpawnedRegions)
		{
			break;
		}
		Regions[Index].bSpawned = true;
		++NumSpawned;
	}
}
