// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"

struct FDANamingProfile;
struct FDANpcGridTime;
struct FDANpcRoutine;
struct FDANpcRoutineRules;
struct FDAWorldTimeRules;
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
	/** Seeds generated names, so the same world seed and the same order of births give the same names. */
	uint64 WorldSeed = 0;
	/** Naming profiles that replace the built-in ones by faction. Null = built-ins only. */
	const TArray<FDANamingProfile>* NamingOverrides = nullptr;
	/** World-clock seconds at sim time 0 past midnight of day 0 (the calendar's start hour and day). For shift hours. */
	double CalendarOffsetSeconds = 0.0;
	/** Daily routines. Null or disabled = needs and shift hours alone decide. */
	const FDANpcRoutineRules* Routines = nullptr;
	/** Routines given to single NPCs in play, by NPC ID. */
	const TMap<int64, FName>* RoutineOverrides = nullptr;
	/** The calendar and sun the routines' hours follow. Null = the sun rises and sets at the same hours all year. */
	const FDAWorldTimeRules* WorldTime = nullptr;

	/** World-clock hour of day (0 up to 24) at a sim time. */
	float HourAt(double SimTimeSeconds) const
	{
		const double Hours = (SimTimeSeconds + CalendarOffsetSeconds) / 3600.0;
		const double Hour = Hours - FMath::FloorToDouble(Hours / 24.0) * 24.0;
		return static_cast<float>(FMath::Clamp(Hour, 0.0, 23.9999));
	}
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

	/**
	 * Runs one fixed step of StepSimSeconds for every living NPC. Appends what happened to OutEvents if given.
	 * Same as BeginStep then ContinueStep for everyone; a sliced step still in progress is finished first.
	 */
	void Step(const FDANpcSimContext& Context, double StepSimSeconds, TArray<FDANpcEvent>* OutEvents = nullptr);

	/**
	 * Time-sliced stepping, so a large world spreads one step over several server frames (Docs/TDD/27).
	 * BeginStep moves sim time on and queues the records that exist now; ContinueStep runs the next of them in ID order.
	 * Each NPC's step reads and writes only its own record, so any split gives exactly the result Step() gives.
	 * NPCs added while a step is in progress wait for the next step, as they would between whole steps.
	 * False (and nothing queued) for a bad step length or while another step is still in progress.
	 */
	bool BeginStep(double StepSimSeconds);

	/** Runs up to MaxNpcs queued records of the step in progress (dead ones count). Returns how many it ran. */
	int32 ContinueStep(const FDANpcSimContext& Context, int32 MaxNpcs, TArray<FDANpcEvent>* OutEvents = nullptr);

	bool IsStepInProgress() const { return SliceCursor < SliceEnd; }

	/** Records still to run in the step in progress, 0 if none. */
	int32 GetStepRecordsLeft() const { return SliceEnd - SliceCursor; }

	/**
	 * Ends every block of shift work under way (Working with no recipe): those NPCs go idle and choose again on the next
	 * step, against the hour then. Crafts are left alone. Returns how many stopped. Server code only (a world-clock jump).
	 */
	int32 EndShiftWork(TArray<FDANpcEvent>* OutEvents = nullptr);

	/**
	 * Kills an NPC permanently. Returns false if the NPC is unknown or already dead.
	 * There is no revive: a dead record stays dead and keeps its ID so family, memories and rumours can point at it.
	 * Killer and Location go on the Died event, where FDANpcSocialSystem turns them into witnesses' memories.
	 * Location defaults to the NPC's home.
	 */
	bool KillNpc(FDANpcId Id, EDANpcDeathCause Cause, TArray<FDANpcEvent>* OutEvents = nullptr,
		const FDAPersonRef& Killer = FDAPersonRef(), const FVector* Location = nullptr);

	// ---- Families. Server only. Links are two-way, need both records to exist, and survive death. ----

	/** Makes Parent a parent of Child. Refused for self links, an existing link, a third parent, or a loop of ancestry. */
	bool LinkParentChild(FDANpcId Parent, FDANpcId Child);

	/**
	 * Marries two living NPCs. Refused if either has a living spouse, or they are parent and child or siblings.
	 * A dead spouse moves to FormerSpouses, so the NPC still counts them as family.
	 */
	bool LinkSpouses(FDANpcId A, FDANpcId B);

	/** Links two NPCs as siblings. NPCs sharing a parent are siblings without this. Refused for close kin of another kind. */
	bool LinkSiblings(FDANpcId A, FDANpcId B);

	/** What Other is to Id (Other is Id's Parent, Child, ...). Siblings through a shared parent count. */
	EDAKinship GetKinship(FDANpcId Id, FDANpcId Other) const;

	/** Id's immediate family, living or dead, sorted by ID without repeats: parents, children, spouses, siblings. */
	void GatherRelatives(FDANpcId Id, TArray<FDANpcId>& OutIds) const;

	/**
	 * Server-only access to a living NPC's memories, for FDANpcSocialSystem. Null for unknown or dead NPCs:
	 * the dead learn nothing new and their memories stay as they were at death.
	 */
	TArray<FDANpcMemory>* GetMutableMemories(FDANpcId Id);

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

	/** Server only: removes up to Amount coins from a living NPC's purse (a theft). Returns the coins removed. */
	int64 TakeCoins(FDANpcId Id, int64 Amount);

	/**
	 * Server-only access to a living NPC's whole record, for the market visit (inventory, coin and next visit time
	 * change together). Null for unknown or dead NPCs.
	 */
	FDANpcRecord* GetMutableLivingNpc(FDANpcId Id);

	/** The next ID AddNpc will hand out. Saved so IDs are never reused after a restart. */
	int64 GetNextNpcId() const { return NextId; }

	/**
	 * One-time fix for NPCs saved before archetypes had StartingItems: every living NPC is given whatever of its
	 * archetype's StartingItems it holds fewer of, as far as its bag has room. Returns how many NPCs got anything.
	 */
	static int32 TopUpStartingItems(const FDAItemCatalog& Catalog, const FDANpcArchetypeSource& Archetypes, TArray<FDANpcRecord>& Npcs);

	/**
	 * Loads saved NPCs into an EMPTY simulation (refused otherwise: a world that already has NPCs would clash on IDs).
	 * Checks that IDs are increasing and below NextNpcId and that every family link agrees both ways. On failure
	 * nothing changes. Server only; used by the persistence section.
	 */
	bool RestoreState(TArray<FDANpcRecord>&& Records, double InSimTimeSeconds, int64 InNextNpcId, FString& OutError);

	/** Total sim seconds stepped since the simulation started. */
	double GetSimTimeSeconds() const { return SimTimeSeconds; }

private:
	FDANpcRecord* FindMutableNpc(FDANpcId Id);

	/** GridTime is null when routines are off. */
	void StepNpc(const FDANpcSimContext& Context, const FDANpcGridTime* GridTime, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, double Dt, TArray<FDANpcEvent>* OutEvents);
	/** Sets Npc.Activity for this hour and ends whatever it was doing that the hour has no place for. Crafts are left to finish. */
	void FollowRoutine(const FDANpcRoutineRules& Rules, const FDANpcRoutine& Routine, const FDANpcGridTime& GridTime, FDANpcRecord& Npc,
		const UDANpcArchetype& Archetype, TArray<FDANpcEvent>* OutEvents) const;
	/** A mealtime: eats something it holds if that fits, before it is really hungry. */
	void EatMeal(const FDANpcRoutineRules& Rules, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, TArray<FDANpcEvent>* OutEvents) const;
	void DecayNeeds(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, double Dt) const;
	void ProgressAction(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, double Dt, TArray<FDANpcEvent>* OutEvents) const;
	void TryEat(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, TArray<FDANpcEvent>* OutEvents) const;
	void ChooseAction(const FDANpcSimContext& Context, FDANpcRecord& Npc, const UDANpcArchetype& Archetype, TArray<FDANpcEvent>* OutEvents) const;
	void Die(FDANpcRecord& Npc, EDANpcDeathCause Cause, TArray<FDANpcEvent>* OutEvents,
		const FDAPersonRef& Killer = FDAPersonRef(), const FVector* Location = nullptr) const;
	/** Applies spawn-time family links through the Link functions, dropping any that are refused. */
	void ApplySpawnFamily(FDANpcId Id, const FDANpcFamily& Requested);
	bool IsAncestorOf(FDANpcId Ancestor, FDANpcId Descendant) const;
	bool ShareAParent(const FDANpcRecord& A, const FDANpcRecord& B) const;

	/** Sim seconds this archetype needs for one craft of Recipe. Never less than 0. */
	static double CraftDurationSimSeconds(const FDANpcSimContext& Context, const UDANpcArchetype& Archetype, const UDARecipeDefinition& Recipe);

	TArray<FDANpcRecord> Npcs;
	TMap<FDANpcId, int32> IndexById;
	int64 NextId = 1;
	double SimTimeSeconds = 0.0;

	/** The step in progress: records [SliceCursor, SliceEnd) still to run, each for SliceStepSeconds. */
	int32 SliceCursor = 0;
	int32 SliceEnd = 0;
	double SliceStepSeconds = 0.0;
};
