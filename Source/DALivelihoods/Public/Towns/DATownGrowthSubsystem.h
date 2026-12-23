// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "Towns/DATownPlots.h"
#include "Towns/DATownTypes.h"
#include "DATownGrowthSubsystem.generated.h"

class ADASettlement;
class FDATownLedger;
class UDAStructureSubsystem;
struct FDANpcBuildOwner;
struct FDAStructureId;

/**
 * Turns what FDATownPlotPlanner decides after each daily count into structure requests (UDAStructureSubsystem), which keeps,
 * saves and shows the buildings. This class remembers nothing itself: every plot is looked up by its key.
 *
 * What goes up on a plot, for whom and from which materials is FDANpcBuilders' (DarkAge Towns > NPC building): a resident
 * claims the plot, a template is drawn up piece by piece, and each day's pieces are paid for from the town's store.
 *
 * Towns only add to the houses placed in the level, on ground that is free of them, of fields and of roads. Server only.
 */
UCLASS()
class DALIVELIHOODS_API UDATownGrowthSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDATownGrowthSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/**
	 * Works through Days days of building in one town, as if each had its daily count of Town. The game uses one day at a
	 * time; more is for the admin command. Returns the steps carried out, or -1 if structures are not loaded yet.
	 */
	int32 RunDays(const ADASettlement& Settlement, const FDATownState& Town, int32 Days);

	/** Buildings the town has put up itself, by stage. */
	TMap<EDATownPlotStage, int32> CountBuildings(FName TownRegion) const;

private:
	void HandleTownsCounted(const FDATownLedger& Ledger);

	/** RunDays, with the number of NPC buildings under way in the world carried from one town to the next. */
	int32 RunTown(const ADASettlement& Settlement, const FDATownState& Town, int32 Days, int32& SitesInWorld);
	/** NPC buildings staked or going up, in every town. */
	int32 CountSitesInWorld() const;

	/** Stakes a plot for Owner. False if nothing was staked: bOutWaiting says it was only for want of materials. */
	bool StakePlot(const ADASettlement& Settlement, const FDATownState& Town, FName PlotKey, const FTransform& Ground, const FDANpcBuildOwner& Owner,
		TMap<FName, int32> Store, FDAStructureId& OutId, bool& bOutWaiting);
	/** Raises a building towards Progress, paying from Store if it has a bill. False if nothing could be done; see StakePlot. */
	bool RaiseBuilding(FDAStructureId Id, float Progress, TMap<FName, int32>& Store, bool& bOutWaiting);

	/** Who owns the houses the town's people have claimed. Houses of the dead pass to their heirs, or to the town. */
	TSet<FDANpcId> SettleOwners(FName TownRegion);
	/** The resident who claims the next plot; no NPC = the town. */
	FDANpcBuildOwner FindClaimant(FName TownRegion, const TSet<FDANpcId>& Taken) const;
	void SetPlotOwner(FDAStructureId Id, FName TownRegion, FDANpcId Npc);
	void LoadRoads();
	void KeepFieldsClear(const ADASettlement& Settlement) const;

	/** Finds level ground with nothing standing on it. False also when the level there is not loaded. */
	bool FindBuildingGround(const FDATownPlotSite& Site, FTransform& OutTransform) const;

	/** Directions roads leave each region in, from the site plan. Empty when the file is not there (packaged builds). */
	TMap<FName, TArray<FVector2D>> RoadsByRegion;
};
