// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "DANpcMemory.generated.h"

struct FDASimRandom;

/** How NPC memory behaves. Tuning only; set in Project Settings > Game > DarkAge Simulation. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcMemoryRules
{
	GENERATED_BODY()

	/** Most memories one NPC keeps. When full, a new memory replaces the least salient one if it matters more. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0", UIMax = "64"))
	int32 Capacity = 24;

	/** Sim hours for a first-hand memory's salience to halve. 336 = two sim weeks (3.5 real days at 4:1). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0"))
	float FirstHandHalfLifeSimHours = 336.f;

	/** Sim hours for a rumour's salience to halve. Hearsay fades faster than what you saw. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0"))
	float RumourHalfLifeSimHours = 72.f;

	/** A memory whose salience falls below this is forgotten. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ForgetBelowSalience = 0.05f;

	/** Starting salience for something seen first-hand. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float WitnessSalience = 0.8f;

	/** Starting salience for something done by or to the NPC. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float InvolvedSalience = 1.f;

	/** Starting salience for a relative's death. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FamilyDeathSalience = 1.f;

	/** Extra salience for a rumour about one of the NPC's own relatives. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float KinRelevanceBonus = 0.3f;

	/** Salience added when an NPC hears a story it already knows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RepeatReinforce = 0.1f;

	/** A rumour is never believed more than this, however many people repeat it. Only first-hand reaches 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MaxRumourConfidence = 0.9f;

	/** Hearing a story again from a source at least as close to the event adds this share of the weaker confidence. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float CorroborationBonus = 0.25f;
};

/** How stories pass between NPCs and what they lose on the way. Tuning only. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcRumourRules
{
	GENERATED_BODY()

	/** How often NPCs talk, in sim minutes. 60 = every sim hour = every 15 real minutes at 4:1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Budget", meta = (ClampMin = "1.0"))
	float GossipIntervalSimMinutes = 60.f;

	/** Conversations each living NPC starts per gossip tick, if the budget allows. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Budget", meta = (ClampMin = "0", UIMax = "4"))
	int32 ConversationsPerNpc = 1;

	/** Hard cap on conversations per gossip tick, whatever the population. NPCs take turns across ticks. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Budget", meta = (ClampMin = "0"))
	int32 MaxConversationsPerTick = 2000;

	/** Stories told per conversation: the speaker's most salient ones that may be retold. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Budget", meta = (ClampMin = "0", UIMax = "4"))
	int32 StoriesPerConversation = 2;

	/** Chance a conversation is with a living relative in the same region rather than a random neighbour. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float FamilyConversationChance = 0.5f;

	/** An NPC retells a given story at most once per this many sim hours, and not before this long after hearing it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour", meta = (ClampMin = "0.0"))
	float RetellCooldownSimHours = 6.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinConfidenceToRetell = 0.15f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float MinSalienceToRetell = 0.2f;

	/** Share of the teller's confidence the listener ends up with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float ConfidenceKeptPerHop = 0.8f;

	/** Share of the teller's salience the listener ends up with. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SalienceKeptPerHop = 0.85f;

	/** Chance per retelling that each detail is forgotten. Once gone, a detail never comes back on that copy. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DropActorChance = 0.12f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DropTargetChance = 0.08f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DropRegionChance = 0.03f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DropLocationChance = 0.35f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DropSeverityChance = 0.15f;

	/** A kept location moves up to this far on X and Y with each retelling. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0", Units = "cm"))
	float LocationBlurPerHopCm = 2500.f;

	/** Each retelling moves the time up to this far either way and adds as much doubt. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0"))
	float TimeBlurPerHopSimHours = 6.f;

	/** Severity is multiplied by 1 + U(-0.5, 1) x this per retelling: on average stories grow. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0", ClampMax = "2.0"))
	float ExaggerationPerHop = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0"))
	float MaxSeverity = 10.f;

	/**
	 * Chance per retelling that what happened changes: an assault becomes a killing, a robbery an assault;
	 * other kinds get a much bigger exaggeration instead. Never changes who did it, so rumour can't frame a player.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour|Fidelity", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float DistortionChance = 0.05f;
};

/** All memory, witness and rumour tuning, as the subsystem passes it to FDANpcSocialSystem. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcSocialRules
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Memory")
	FDANpcMemoryRules Memory;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour")
	FDANpcRumourRules Rumour;

	/** Living NPCs in the same region whose home is within this distance of an incident see it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Witnesses", meta = (ClampMin = "0.0", Units = "cm"))
	float WitnessRadiusCm = 3000.f;

	/** Most witnesses per incident, nearest first. Keeps a killing in a crowded square cheap. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Witnesses", meta = (ClampMin = "0"))
	int32 MaxWitnessesPerIncident = 16;

	/** World seed for every rumour roll. Same seed + same world = same rumours. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rumour")
	int64 Seed = 0x0DA5EED;
};

/** What Remember did with a memory. */
enum class EDARememberResult : uint8
{
	/** New fact, stored in a free slot. */
	Added,
	/** New fact, stored by forgetting the least salient memory. */
	AddedByEviction,
	/** Already known; salience and maybe confidence went up. */
	Reinforced,
	/** Already known; the new copy was better and replaced the details. */
	Updated,
	/** Not stored: too faint, or memory full of things that matter more. */
	Ignored,
};

/**
 * The rules for one NPC's memories, as static functions over the record's TArray<FDANpcMemory>.
 * Plain C++, no state, deterministic. FDANpcSocialSystem decides who learns what; this decides how it is kept.
 */
struct DASIMULATION_API FDANpcMemoryBank
{
	/**
	 * Stores a memory. At most one memory per FactId: hearing the same story again reinforces it instead of
	 * adding a copy. First-hand knowledge always wins over rumour. When full, the least salient memory
	 * (then the oldest, then the lowest FactId) is forgotten if the new one is more salient.
	 */
	static EDARememberResult Remember(TArray<FDANpcMemory>& Memories, const FDANpcMemory& NewMemory, const FDANpcMemoryRules& Rules);

	/** Fades every memory's salience over DtSimSeconds and forgets those below the threshold. Returns how many were forgotten. */
	static int32 Fade(TArray<FDANpcMemory>& Memories, const FDANpcMemoryRules& Rules, double DtSimSeconds);

	/** The salience multiplier for a memory after DtSimSeconds. */
	static double FadeFactor(const FDANpcMemory& Memory, const FDANpcMemoryRules& Rules, double DtSimSeconds);

	/**
	 * The listener's copy of a story the teller retells: one more hop, less confidence and salience, details
	 * possibly forgotten, blurred or (rarely) distorted. Every roll comes from Random, so the same seed gives the same copy.
	 */
	static FDANpcMemory Retell(const FDANpcMemory& Told, FDANpcId Teller, double NowSimSeconds, const FDANpcSocialRules& Rules, FDASimRandom& Random);

	/** True when the teller may pass this memory on now. */
	static bool CanRetell(const FDANpcMemory& Memory, double NowSimSeconds, const FDANpcRumourRules& Rules);

	static const FDANpcMemory* FindFact(const TArray<FDANpcMemory>& Memories, int64 FactId);

	/** What a rumour can turn this kind into, or the same kind if it can't escalate. */
	static EDAFactKind EscalatedKind(EDAFactKind Kind);
};
