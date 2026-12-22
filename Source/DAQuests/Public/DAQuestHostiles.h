// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"

/** One enemy spawn region as hunt quests see it: where it is, what it is called and what it fields. */
struct DAQUESTS_API FDAQuestNearbySpawn
{
	FVector Location = FVector::ZeroVector;
	FName RegionName;
	TArray<FName> EnemyIds;
};

/**
 * Picks what a town's hunt quests ask for from what actually lives near it, so a village beside a Rootrot field asks
 * for root-touched and rootsick boar, and a town by a Hearthcrown outlaw camp asks for poachers and levy deserters.
 * Pure: the quest subsystem gathers the spawn regions and the town centre.
 */
namespace DAQuestHostiles
{
	/**
	 * Hunt targets for QuestRegion. Spawn regions named QuestRegion always count; others count when within Radius of
	 * Centre (if bHasCentre). Nearest regions first, each enemy once, only those IsHuntable accepts, at most MaxKinds.
	 * Empty if nothing fits: the caller then falls back to the configured hostiles.
	 */
	DAQUESTS_API TArray<FName> Pick(FName QuestRegion, const FVector& Centre, bool bHasCentre, TConstArrayView<FDAQuestNearbySpawn> Spawns,
		float Radius, int32 MaxKinds, TFunctionRef<bool(FName)> IsHuntable);

	/** The default filter: a known enemy that is not a boss (bosses are not a chore for hire) and not a shy animal. */
	DAQUESTS_API bool IsHuntableEnemy(FName EnemyId);
}
