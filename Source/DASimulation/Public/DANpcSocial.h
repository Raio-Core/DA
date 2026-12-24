// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcMemory.h"
#include "DANpcTypes.h"
#include "DANpcSocial.generated.h"

class FDANpcSimulation;
struct FDASimRandom;

/** Which side of a fact a belief query is about. */
UENUM(BlueprintType)
enum class EDABeliefRole : uint8
{
	/** What they believe the person did. Infamy and bounties use this. */
	AsActor,
	/** What they believe was done to the person. */
	AsTarget,
	Either,
};

/** One story, as a region's living NPCs believe it. Copies of a fact that were distorted into another kind are counted apart. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDABelievedFact
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	int64 FactId = 0;

	/** What they believe happened. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	EDAFactKind Kind = EDAFactKind::None;

	/** Living NPCs in the region who believe it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	int32 Believers = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	float MeanConfidence = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	float MaxConfidence = 0.f;

	/** Mean severity among believers who remember how bad it was. 0 if none do. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	float MeanSeverity = 0.f;

	/** Believers who saw it or were involved, rather than heard it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	int32 FirstHandBelievers = 0;
};

/**
 * What the living NPCs of one region believe about one person. This is the hook for infamy and bounties:
 * it reads NPC memories only, so it reflects rumour (with its gaps and exaggerations), not server truth.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDAPersonBeliefs
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	FDAPersonRef Person;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	FName Region;

	/** Living NPCs whose home is in the region. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	int32 LivingNpcs = 0;

	/** Living NPCs in the region who believe at least one matching fact. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	int32 Believers = 0;

	/** Most widely believed first, then by FactId. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Beliefs")
	TArray<FDABelievedFact> Facts;

	/** Facts of Kind believed by at least MinBelievers NPCs at a mean confidence of at least MinMeanConfidence. */
	int32 CountFacts(EDAFactKind Kind, float MinMeanConfidence = 0.f, int32 MinBelievers = 1) const;

	/** Share of the region's living NPCs who believe anything matching, 0..1. */
	float GetShareBelieving() const { return LivingNpcs > 0 ? static_cast<float>(Believers) / static_cast<float>(LivingNpcs) : 0.f; }
};

/** What the last gossip tick did. For budgets, logs and tests. */
struct FDASocialTickStats
{
	int32 Conversations = 0;
	int32 StoriesTold = 0;
	int32 Learned = 0;
	int32 Evicted = 0;
	int32 Reinforced = 0;
	int32 Ignored = 0;
	int32 Forgotten = 0;
};

/**
 * Memories, witnesses, grief and rumour for the living world, as plain C++ over FDANpcSimulation's records.
 * UDANpcSimulationSubsystem owns one and feeds it the events of each step and the passing sim time.
 *
 * - Incidents: server code reports a fact; living NPCs in the region near it witness it, the NPCs involved remember it.
 * - Deaths: every Died event becomes a fact (Killed if a killer is known, else Died). Living relatives remember
 *   the death, but not who did it unless they saw it.
 * - Gossip: every GossipIntervalSimMinutes, NPCs talk to a relative or a neighbour in their home region and pass
 *   on their most salient stories, which lose confidence and detail at each hop. Memories fade at the same tick.
 * - Beliefs: QueryBeliefs answers "what do the NPCs here think this person did".
 *
 * Budget per gossip tick: fading touches every living NPC's memories (at most Alive x Capacity entries);
 * talking is capped at MaxConversationsPerTick conversations x StoriesPerConversation stories, each merged
 * into a list of at most Capacity. NPCs take turns across ticks when the cap bites.
 *
 * Determinism: every roll comes from a generator seeded by (Rules.Seed, gossip tick number, speaker ID,
 * conversation number), and NPCs are visited in ID order, so the same world and seed give the same rumours.
 *
 * Dead NPCs neither tell nor hear anything; their memories stay as they were at death.
 */
class DASIMULATION_API FDANpcSocialSystem
{
public:
	/**
	 * Records something that happened. Assigns and returns the fact's ID (0 if Fact.Kind is None).
	 * Witnesses: living NPCs whose home is in Fact.Region and within WitnessRadiusCm of Fact.Location, nearest
	 * first, at most MaxWitnessesPerIncident. The actor and target, if they are living NPCs, remember it as Involved.
	 */
	int64 ReportIncident(FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, const FDANpcFact& Fact);

	/** Turns Died events (from FirstIndex on) into facts, witnesses and grieving relatives. Other events are ignored for now. */
	void HandleEvents(FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, const TArray<FDANpcEvent>& Events, int32 FirstIndex = 0);

	/** Moves the gossip clock on by one simulation step; runs a gossip tick when an interval has passed. */
	void Advance(FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, double StepSimSeconds);

	/** One gossip tick right now: fade memories by FadeSimSeconds, then conversations within the budget. */
	void RunGossipTick(FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, double FadeSimSeconds);

	/**
	 * What living NPCs whose home is in Region believe about Person. Only memories with Confidence >= MinConfidence count.
	 * Cost: one pass over the records plus the memories of the region's NPCs.
	 */
	static void QueryBeliefs(const FDANpcSimulation& Sim, FName Region, const FDAPersonRef& Person, EDABeliefRole Role,
		float MinConfidence, FDAPersonBeliefs& OutBeliefs);

	/**
	 * Living NPCs whose home is in Region who believe that Actor did the fact FactId, still as Kind (a copy bent into
	 * another kind doesn't count), with Confidence >= MinConfidence. Infamy uses it to ask "has word of this killing
	 * reached enough people?". Same cost as QueryBeliefs.
	 */
	static int32 CountBelieversOfFact(const FDANpcSimulation& Sim, FName Region, const FDAPersonRef& Actor, int64 FactId, EDAFactKind Kind,
		float MinConfidence);

	const FDASocialTickStats& GetLastTickStats() const { return Stats; }
	int64 GetGossipTickCount() const { return GossipTicks; }
	int64 GetNextFactId() const { return NextFactId; }
	double GetPendingGossipSeconds() const { return PendingGossipSeconds; }
	int64 GetLastSpeakerId() const { return LastSpeakerId; }

	/** Puts the gossip clocks back after a load. Fact IDs must never repeat, and turn order carries on. */
	void RestoreClocks(int64 InNextFactId, double InPendingGossipSeconds, int64 InGossipTicks, int64 InLastSpeakerId)
	{
		NextFactId = FMath::Max<int64>(1, InNextFactId);
		PendingGossipSeconds = FMath::Max(0.0, InPendingGossipSeconds);
		GossipTicks = FMath::Max<int64>(0, InGossipTicks);
		LastSpeakerId = FMath::Max<int64>(0, InLastSpeakerId);
	}

private:
	void Remember(FDANpcSimulation& Sim, const FDANpcMemoryRules& Rules, FDANpcId Npc, const FDANpcMemory& Memory);
	FDANpcId PickListener(const FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, int32 SpeakerIndex, FDASimRandom& Random);
	void Converse(FDANpcSimulation& Sim, const FDANpcSocialRules& Rules, FDANpcId Speaker, FDANpcId Listener, double Now, FDASimRandom& Random);
	bool IsRelativeOf(const FDANpcSimulation& Sim, FDANpcId Npc, const FDAPersonRef& Person) const;

	/** Saved with the world (see the TDD): fact IDs must never repeat, and the gossip clock and turn order carry on. */
	int64 NextFactId = 1;
	double PendingGossipSeconds = 0.0;
	int64 GossipTicks = 0;
	/** ID of the last NPC that spoke; the next tick starts after it. */
	int64 LastSpeakerId = 0;

	FDASocialTickStats Stats;

	// Scratch buffers reused every tick so gossip doesn't allocate in steady state.
	TArray<int32> ScratchAlive;
	TMap<FName, TArray<int32>> ScratchRegions;
	TArray<FDANpcId> ScratchRelatives;
	TArray<FDANpcId> ScratchCandidates;
	TArray<int32> ScratchStories;
};
