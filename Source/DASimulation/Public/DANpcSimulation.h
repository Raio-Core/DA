// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"

class FDAItemCatalog;
class FDANpcArchetypeSource;
class UDANpcArchetype;
class UDARecipeDefinition;

/** Everything a step reads but does not own. Passed in each call so the core keeps no pointers. */
struct FDANpcSimContext
{
	FDANpcSimContext(const FDAItemCatalog& InCatalog, const FDANpcArchetypeSource& InArchetypes, double InTimeRatio)
		: Catalog(InCatalog), Archetypes(InArchetypes), TimeRatio(InTimeRatio)
	{
	}

	const FDAItemCatalog& Catalog;
	const FDANpcArchetypeSource& Archetypes;
	/** Sim seconds per real second. Converts recipe CraftSeconds (real time) into sim time. */
	double TimeRatio = 4.0;
};

/**
 * The living-world simulation as plain C++: every NPC record and the rules that move them forward.
 * No UObject, actor or world, so it is deterministic and unit-testable. UDANpcSimulationSubsystem owns one
 * and feeds it fixed steps on the server.
 *
 * Determinism: NPCs are processed in ID order (IDs only grow and records are never removed), there is no
 * randomness yet, and every step is the same length. Same records + same data + same steps = same result.
 *
 * Authority: this is server state. Nothing here is reachable from a client RPC.
 */
class DASIMULATION_API FDANpcSimulation
{
public:
	/** Creates a living NPC from an archetype. Returns an invalid ID if the archetype is unknown. */
	FDANpcId AddNpc(const FDANpcSimContext& Context, const FDANpcSpawnParams& Params);

	/** Runs one fixed step of StepSimSeconds for every living NPC. Appends what happened to OutEvents if given. */
	void Step(const FDANpcSimContext& Context, double StepSimSeconds, TArray<FDANpcEvent>* OutEvents = nullptr);

	/**
	 * Kills an NPC permanently. Returns false if the NPC is unknown or already dead.
	 * There is no revive: a dead record stays dead and keeps its ID so family, memories and rumours can point at it.
	 */
	bool KillNpc(FDANpcId Id, EDANpcDeathCause Cause, TArray<FDANpcEvent>* OutEvents = nullptr);

	const FDANpcRecord* FindNpc(FDANpcId Id) const;
	const TArray<FDANpcRecord>& GetNpcs() const { return Npcs; }
	int32 NumNpcs() const { return Npcs.Num(); }
	int32 NumAlive() const;

	/** Living NPCs whose home is within Radius of Origin, in ID order. The hook for spawning actors near players later. */
	void GatherAliveNpcsNear(const FVector& Origin, double Radius, TArray<FDANpcId>& OutIds) const;

	/**
	 * Server-only access to a living NPC's inventory, for trades, loot and rewards that go through the shared
	 * FDAInventory rules. Returns null for unknown or dead NPCs (looting the dead is a later, explicit API).
	 */
	FDAInventory* GetMutableInventory(FDANpcId Id);

	/** Total sim seconds stepped since the simulation started. */
	double GetSimTimeSeconds() const { return SimTimeSeconds; }

private:
	FDANpcRecord* FindMutableNpc(FDANpcId Id);

	void StepNpc(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, double Dt, TArray<FDANpcEvent>* OutEvents);
	void DecayNeeds(FDANpcRecord& Npc, const UDANpcArchetype& Archetype, double Dt) const;
	void ProgressAction(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, double Dt, TArray<FDANpcEvent>* OutEvents) const;
	void TryEat(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, TArray<FDANpcEvent>* OutEvents) const;
	void ChooseAction(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, TArray<FDANpcEvent>* OutEvents) const;
	void Die(FDANpcRecord& Npc, EDANpcDeathCause Cause, TArray<FDANpcEvent>* OutEvents) const;

	/** Sim seconds this archetype needs for one craft of Recipe. Never less than 0. */
	static double CraftDurationSimSeconds(const FDANpcSimContext& Context, const UDANpcArchetype& Archetype, const UDARecipeDefinition& Recipe);

	TArray<FDANpcRecord> Npcs;
	TMap<FDANpcId, int32> IndexById;
	int64 NextId = 1;
	double SimTimeSeconds = 0.0;
};
