// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Towns/DATownPlots.h"
#include "Towns/DATownTypes.h"
#include "DATownGrowthSubsystem.generated.h"

class ADASettlement;
class FDATownLedger;

/**
 * Turns what FDATownPlotPlanner decides after each daily count into structure requests (UDAStructureSubsystem), which keeps,
 * saves and shows the buildings. This class remembers nothing itself: every plot is looked up by its key.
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
	void LoadRoads();
	void KeepFieldsClear(const ADASettlement& Settlement) const;

	/** Finds level ground with nothing standing on it. False also when the level there is not loaded. */
	bool FindBuildingGround(const FDATownPlotSite& Site, FTransform& OutTransform) const;

	/** Directions roads leave each region in, from the site plan. Empty when the file is not there (packaged builds). */
	TMap<FName, TArray<FVector2D>> RoadsByRegion;
};
