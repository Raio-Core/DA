// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Towns/DATownTypes.h"
#include "DATownPlots.generated.h"

/**
 * Which of a town's building plots rise, empty and fall to ruin. Pure rules, run once per world day after the town count:
 * plots and the count go in, a short list of steps comes out. The buildings themselves are owned by the shared structure
 * record; nothing here is saved, draws anything or spends materials.
 */

UENUM(BlueprintType)
enum class EDATownPlotStage : uint8
{
	/** Bare ground. */
	Free,
	/** Marked out with stakes. */
	Staked,
	Building,
	Standing,
	/** Boarded up, or left half built. */
	Derelict,
	Ruined,
};

/** One plot as it is today. Plots are listed from the town's heart outwards; plot 0 is the hall or first house. */
struct DALIVELIHOODS_API FDATownPlotView
{
	EDATownPlotStage Stage = EDATownPlotStage::Free;
	/** 0..1. A derelict below 1 was never finished. */
	float Progress = 0.f;
	/** World days since the stage last changed. */
	double DaysInStage = 0.0;
	/** Never touched, but it counts as a building if it stands: placed houses, and free ground that cannot be built on. */
	bool bProtected = false;
};

enum class EDATownPlotStep : uint8
{
	/** Free -> Staked. */
	Stake,
	/** Raise Progress to the given value; 1 finishes the building. */
	Build,
	/** Staked -> Free, nothing was built yet. */
	Unstake,
	/** Standing or Building -> Derelict. */
	Abandon,
	/** Derelict -> Standing, or back to Building if it was never finished. */
	Reoccupy,
	/** Derelict -> Ruined. */
	Collapse,
	/** Ruined -> Free. */
	Clear,
};

struct DALIVELIHOODS_API FDATownPlotAction
{
	EDATownPlotStep Step = EDATownPlotStep::Stake;
	int32 Plot = INDEX_NONE;
	/** Build only. */
	float Progress = 0.f;
};

USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDATownPlotRules
{
	GENERATED_BODY()

	/** A thriving town builds this share more than its people strictly need. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plots", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float ThrivingExtra = 0.5f;

	/** Buildings a town keeps beyond its need before it starts boarding them up. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plots", meta = (ClampMin = "0"))
	int32 SpareBuildings = 1;

	/** Trades that put up buildings. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plots")
	TArray<FName> BuilderRoles = {TEXT("Carpenter"), TEXT("Labourer")};

	/** Builders one site keeps busy. A town with at least one builder can always run one site. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plots", meta = (ClampMin = "1"))
	int32 BuildersPerSite = 3;

	/** World days a full crew takes from first post to finished roof. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plots", meta = (ClampMin = "0.1"))
	float BuildDays = 4.f;

	/** Distance between neighbouring plots. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "500.0", Units = "cm"))
	float PlotSpacing = 1700.f;

	/** Half depth and half width of a plot. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "100.0", Units = "cm"))
	FVector2D PlotHalfExtent = FVector2D(550.0, 500.0);

	/** Open ground kept around the heart of the town. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0.0", Units = "cm"))
	float OpenMiddle = 1500.f;

	/** Half the width kept clear along a road, measured to the plot's corner. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Ground", meta = (ClampMin = "0.0", Units = "cm"))
	float RoadHalfWidth = 300.f;

	/** World days a boarded-up building stands before it falls in. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Plots", meta = (ClampMin = "0.0"))
	float RuinAfterDays = 20.f;

	/** Buildings under way at once, whatever the crews. -1 = no limit. Not edited here: worked out per town from FDANpcBuildRules. */
	int32 MaxSites = -1;
};

/** Ground a town could build on. */
struct DALIVELIHOODS_API FDATownPlotSite
{
	/** <Region>_Plot<east><north> in grid steps, e.g. Region_town_01_Plot-2+1. Names a place, so new settings never swap plots. */
	FName Key;
	/** At the height of the town's centre; the real ground is found when building starts. */
	FVector Location = FVector::ZeroVector;
	/** Faces the heart of the town. */
	double Yaw = 0.0;
	bool bOnRoad = false;
};

struct DALIVELIHOODS_API FDATownPlotPlanner
{
	/**
	 * A town's building ground, nearest the heart first: a loose grid out to Radius, with the middle kept open. RoadsOut are
	 * directions roads leave in; plots across one are marked. Always the same for the same town.
	 */
	static TArray<FDATownPlotSite> PlanSites(FName TownRegion, const FVector& Centre, float Radius, const TArray<FVector2D>& RoadsOut, const FDATownPlotRules& Rules);

	/**
	 * Today's steps, at most one per plot. A town starts, reoccupies or boards up at most one building a day, so change
	 * can be watched. FoundedBuildings is how many it was founded with. Town.Latest must be today's count.
	 */
	static TArray<FDATownPlotAction> PlanDay(const FDATownState& Town, int32 FoundedBuildings, const TArray<FDATownPlotView>& Plots, const FDATownPlotRules& Rules);

	/** People here today in trades that build. */
	static int32 CountBuilders(const FDATownState& Town, const FDATownPlotRules& Rules);

	/** Buildings the town's people need, times 1 + Extra. 0 for an empty or unfounded town. */
	static int32 CountNeeded(const FDATownState& Town, int32 FoundedBuildings, float Extra);
};
