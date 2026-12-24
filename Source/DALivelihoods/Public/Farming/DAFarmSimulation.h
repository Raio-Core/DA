// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Farming/DAFarmTypes.h"

class FDAItemCatalog;
class FDANpcSimulation;
struct FDANpcRecord;

/** Everything a farm step reads or writes but does not own. */
struct FDAFarmStepContext
{
	FDAFarmStepContext(const FDAItemCatalog& InCatalog, FDANpcSimulation& InNpcs, const FDAFarmRules& InRules, EDASeason InSeason)
		: Catalog(InCatalog), Npcs(InNpcs), Rules(InRules), Season(InSeason)
	{
	}

	const FDAItemCatalog& Catalog;
	/** Harvests and produce go into NPC inventories through the shared FDAInventory rules; feed comes out of them. */
	FDANpcSimulation& Npcs;
	const FDAFarmRules& Rules;
	EDASeason Season = EDASeason::Spring;
	/** Role of an archetype; defaults to DANpcArchetypePresets::GetRole. Tests and custom archetype assets can replace it. */
	TFunction<FName(FName ArchetypeId)> RoleOf;
	/**
	 * How hard the weather is in a region right now, 0 (calm) to 1 (storm, blizzard); it slows work at the workings.
	 * Unset = calm everywhere (tests, the year test). UDAFarmSubsystem reads it from the region's weather.
	 */
	TFunction<float(FName Region)> WeatherHardshipOf;
};

/**
 * Village fields, household plots and animal pens as plain C++: crops grow on sim time, animals eat, lay, breed and
 * starve, and NPCs choose farm jobs (sow, tend, harvest, feed, collect, slaughter) from their needs and household.
 * No UObject, actor or world. UDAFarmSubsystem owns one and steps it on the server.
 *
 * Food flow: every harvested or collected unit goes straight into the working NPC's own inventory (or their household
 * head's when theirs is full), as shared item definitions. Market visits, eating and crafting then use it like any
 * other stock. Nothing here creates items for a player, and nothing is reachable from a client.
 *
 * Determinism: sites are processed in key order and NPCs in ID order, with no randomness. Same data, same result.
 */
class DALIVELIHOODS_API FDAFarmSimulation
{
public:
	/** Adds a plot, or updates where an existing one with the same key is (its crop and state are kept). */
	bool AddPlot(const FDAFarmPlot& Plot);

	/** Adds a pen with the given animals, or updates where an existing one with the same key is (its animals are kept). */
	bool AddPen(const FDAAnimalPen& Pen);

	bool RemoveSite(FName Key);

	/** Runs one step of StepSimSeconds: growth, animals, owners, then each NPC's farm job. Long gaps are split into hours. */
	void Step(const FDAFarmStepContext& Context, double StepSimSeconds, TArray<FDAFarmEvent>* OutEvents = nullptr);

	const FDAFarmPlot* FindPlot(FName Key) const;
	const FDAAnimalPen* FindPen(FName Key) const;
	FDAFarmPlot* FindMutablePlot(FName Key);
	FDAAnimalPen* FindMutablePen(FName Key);
	const TArray<FDAFarmPlot>& GetPlots() const { return Plots; }
	const TArray<FDAAnimalPen>& GetPens() const { return Pens; }

	/** Where NpcId last did a farm job, if within the last MaxAgeSimHours. The hook for NPC bodies to walk to the fields. */
	bool GetRecentWorkSite(FDANpcId NpcId, double NowSimSeconds, double MaxAgeSimHours, FVector& OutLocation, FName& OutSite) const;

	/** The NPCs who share Owner's household plot: Owner, their spouse, parents and children, living only, in ID order. */
	static void GatherHousehold(const FDANpcSimulation& Npcs, FDANpcId Owner, TArray<FDANpcId>& OutIds);

	/**
	 * Loads saved sites. A saved site whose key is already registered (its marker began play first) overwrites that site's
	 * state but keeps the marker's location; the rest are kept as they were saved, for markers that register later.
	 */
	void RestoreSaved(TArray<FDAFarmPlot>&& SavedPlots, TArray<FDAAnimalPen>&& SavedPens);
	/** The same, with the workers' saved skills and tools. */
	void RestoreSaved(TArray<FDAFarmPlot>&& SavedPlots, TArray<FDAAnimalPen>&& SavedPens, TArray<FDAFarmWorker>&& SavedWorkers);

	/** Every worker's skills and tools at the workings, in NPC ID order, for the save and for inspection. */
	const TArray<FDAFarmWorker>& GetWorkers() const { return Workers; }
	const FDAFarmWorker* FindWorker(FDANpcId NpcId) const;
	/** NpcId's skill (0..100) in SkillId at the workings, or their starting skill if they have not worked yet. */
	float GetWorkerSkill(const FDACropSpec& Working, FDANpcId NpcId) const;

	/** Sim seconds stepped so far. */
	double GetSimTimeSeconds() const { return SimTimeSeconds; }

private:
	struct FWorkRecord
	{
		double NextJobSimTime = 0.0;
		double LastJobSimTime = -1.0;
		FName Site;
		FVector Location = FVector::ZeroVector;
	};

	void StepChunk(const FDAFarmStepContext& Context, double Dt, TArray<FDAFarmEvent>* OutEvents);
	void GrowPlots(const FDAFarmStepContext& Context, double Hours, TArray<FDAFarmEvent>* OutEvents);
	void LivePens(const FDAFarmStepContext& Context, double Hours, TArray<FDAFarmEvent>* OutEvents);
	void ResolveOwners(const FDAFarmStepContext& Context, TArray<FDAFarmEvent>* OutEvents);
	void RunJobs(const FDAFarmStepContext& Context, TArray<FDAFarmEvent>* OutEvents);
	/** Does the best job open to Npc. True if they did one. */
	bool DoBestJob(const FDAFarmStepContext& Context, const FDANpcRecord& Npc, TArray<FDAFarmEvent>* OutEvents);

	int32 MealsInHand(const FDAFarmStepContext& Context, FDANpcId Npc) const;
	bool CanWorkSite(const FDAFarmStepContext& Context, const FDANpcRecord& Npc, EDAFarmOwnership Ownership, FDANpcId Owner, FName Region, const FVector& Location) const;
	/** Puts Count of Item in Worker's inventory, or the household owner's if the worker's is full. Returns units placed. */
	int32 GiveToHousehold(const FDAFarmStepContext& Context, FDANpcId Worker, FDANpcId Owner, FName Item, int32 Count) const;
	void Emit(TArray<FDAFarmEvent>* OutEvents, EDAFarmEventType Type, FDANpcId Npc, FName Site, const FVector& Location, FName Subject, int32 Count) const;
	void SortSites();
	FDAFarmWorker& FindOrAddWorker(FDANpcId NpcId);
	/** Brings a working's load home: size from skill, tool, vigour and richness; then wear, learning and depletion. */
	bool WorkLoad(const FDAFarmStepContext& Context, const FDANpcRecord& Npc, FDAFarmPlot& Plot, const FDACropSpec& Crop, TArray<FDAFarmEvent>* OutEvents);

	TArray<FDAFarmPlot> Plots;
	TArray<FDAAnimalPen> Pens;
	TMap<FDANpcId, FWorkRecord> Work;
	/** Saved: skills and tool condition at the workings, sorted by NPC ID. */
	TArray<FDAFarmWorker> Workers;
	double SimTimeSeconds = 0.0;
};
