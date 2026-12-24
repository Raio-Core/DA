// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Templates/Function.h"
#include "VillageHealth/DAVillageHealthTypes.h"

class FDANpcSimulation;
struct FDAFarmPlot;

/**
 * The village-health rules as plain C++: count what the simulation holds per region, turn the counts into levels, smooth
 * the work levels, and pick markers. No UObject, actor or world, so it is deterministic and unit-testable.
 * UDAVillageHealthSubsystem calls these on the server; nothing here is reachable from a client.
 */
struct DALIVELIHOODS_API FDAVillageHealthMath
{
	/** Turns one settlement's counts into levels. Markers are left empty (see SelectMarkers). */
	static FDAVillageHealth Compute(FName InRegion, const FDAVillageHealthInputs& In, const FDAVillageHealthRules& Rules);

	/**
	 * Moves the work levels (hearth, smithy, workshop, mill) of Target only part of the way from Previous, by Alpha (0 to 1).
	 * A village that has just emptied or just been founded snaps (smoke does not linger over the dead). Distress is never smoothed.
	 */
	static void SmoothActivity(const FDAVillageHealth& Previous, FDAVillageHealth& Target, float Alpha);

	/**
	 * Adds every NPC record to its home region's counts: living, hungry, starving, fed, crafters at work, grain held, deaths
	 * (all and recent) and the distinct recent crimes the living remember happening in their own region.
	 * Only regions already in InOut are filled, so callers decide which regions are settlements.
	 * RoleOf gives an archetype's role (DANpcArchetypePresets::GetRole by default).
	 */
	static void GatherNpcs(const FDANpcSimulation& Npcs, const TSet<FName>& GrainItems, const FDAVillageHealthRules& Rules,
		TFunctionRef<FName(FName ArchetypeId)> RoleOf, TMap<FName, FDAVillageHealthInputs>& InOut);

	/** Adds farm plots to their region's counts (regions already in InOut only). */
	static void GatherPlots(const TArray<FDAFarmPlot>& Plots, TMap<FName, FDAVillageHealthInputs>& InOut);

	/** Puts markers in show order (salt rings, wells, fields; then by key) and keeps at most Max. */
	static void SelectMarkers(TArray<FDAVillageMarker>& InOut, int32 Max);

	/** Where a salt ring goes: on the settlement's edge, on the side of Toward. Straight "north" (+X) when Toward is the centre. */
	static FVector SaltRingSpot(const FVector& Centre, float Radius, const FVector& Toward);

	/** True for the roles that work a workshop: carpenter, smith, tanner, cook. */
	static bool IsCraftRole(FName Role);
};

/**
 * Client side: turns DeadTotal rises into bell tolls. The first time a settlement is seen (joining a server, a settlement
 * coming into view) nothing tolls, so nobody hears a year of funerals on login. Pure; owned by UDAVillageTellsSubsystem.
 */
class DALIVELIHOODS_API FDAVillageBellTracker
{
public:
	/** Tolls owed for this settlement now: the rise since last seen, at most MaxTolls. 0 on first sight or if it went down. */
	int32 Observe(FName InRegion, int32 DeadTotal, int32 MaxTolls);

	void Reset() { Seen.Reset(); }

private:
	TMap<FName, int32> Seen;
};
