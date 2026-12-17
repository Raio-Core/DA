// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "GameplayTagContainer.h"
#include "Items/DAInventory.h"
#include "Items/DAItemTypes.h"
#include "DANpcTypes.generated.h"

/**
 * Stable NPC identity. Assigned once by the simulation, never reused, and stored by saves, family links,
 * memories and rumours. 0 is "no NPC".
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcId
{
	GENERATED_BODY()

	FDANpcId() = default;
	explicit FDANpcId(int64 InValue) : Value(InValue) {}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	int64 Value = 0;

	bool IsValid() const { return Value > 0; }

	bool operator==(const FDANpcId& Other) const { return Value == Other.Value; }
	bool operator!=(const FDANpcId& Other) const { return Value != Other.Value; }
	bool operator<(const FDANpcId& Other) const { return Value < Other.Value; }

	friend uint32 GetTypeHash(const FDANpcId& Id) { return GetTypeHash(Id.Value); }
};

/** The needs every NPC has. Values run from 0 (depleted) to 1 (fully satisfied). */
UENUM(BlueprintType)
enum class EDANeed : uint8
{
	Hunger,
	Rest,
	Safety,
};

/** Current level of each need, 0..1. Kept as named fields so Blueprints and the details panel can read them. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANeedValues
{
	GENERATED_BODY()

	static constexpr int32 NumNeeds = 3;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Needs")
	float Hunger = 1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Needs")
	float Rest = 1.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Needs")
	float Safety = 1.f;

	float Get(EDANeed Need) const
	{
		switch (Need)
		{
		case EDANeed::Hunger: return Hunger;
		case EDANeed::Rest:   return Rest;
		case EDANeed::Safety: return Safety;
		}
		return 0.f;
	}

	/** Sets a need, clamped to 0..1. */
	void Set(EDANeed Need, float Value)
	{
		const float Clamped = FMath::Clamp(Value, 0.f, 1.f);
		switch (Need)
		{
		case EDANeed::Hunger: Hunger = Clamped; break;
		case EDANeed::Rest:   Rest = Clamped; break;
		case EDANeed::Safety: Safety = Clamped; break;
		}
	}

	void Add(EDANeed Need, float Delta) { Set(Need, Get(Need) + Delta); }

	bool operator==(const FDANeedValues& Other) const
	{
		return Hunger == Other.Hunger && Rest == Other.Rest && Safety == Other.Safety;
	}
	bool operator!=(const FDANeedValues& Other) const { return !(*this == Other); }
};

/** What an NPC is doing right now. Eating is instant and happens on top of any action. */
UENUM(BlueprintType)
enum class EDANpcAction : uint8
{
	Idle,
	/** Recovers Rest and Safety at home until both are satisfied. */
	Resting,
	/** Crafting CurrentRecipeId from the shared recipes; inputs are taken when the timer ends. */
	Working,
};

/** Why an NPC died. Death is permanent whatever the cause. */
UENUM(BlueprintType)
enum class EDANpcDeathCause : uint8
{
	None,
	/** Hunger sat at 0 longer than the archetype allows. */
	Starvation,
	/** Killed by server code: combat, an execution, a script. */
	Killed,
	/** Reserved for ageing, not simulated yet. */
	OldAge,
};

/**
 * Family links. Placeholder data for now: the simulation stores and copies these but does not create
 * families, births or inheritance yet (see Docs/TDD/07-NPC-Simulation.md, Next steps).
 * Links point at IDs, so a dead parent stays a parent.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcFamily
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Family")
	FDANpcId Mother;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Family")
	FDANpcId Father;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Family")
	FDANpcId Spouse;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Family")
	TArray<FDANpcId> Children;

	bool operator==(const FDANpcFamily& Other) const
	{
		return Mother == Other.Mother && Father == Other.Father && Spouse == Other.Spouse && Children == Other.Children;
	}
};

/**
 * One thing an NPC remembers. Placeholder shape for the memory and rumour systems: nothing writes these
 * yet. Memories are about IDs (an NPC, a player's persistent ID later) so they survive actors coming and going.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcMemory
{
	GENERATED_BODY()

	/** What happened, e.g. NPC.Memory.Witnessed.Murder. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	FGameplayTag Kind;

	/** Who it was about, when it was about an NPC. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	FDANpcId Subject;

	/** Simulation time it happened, in sim seconds. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	double SimTime = 0.0;

	/** 1 = first-hand and vivid. Rumours arrive weaker and fade; forgetting removes the memory. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	float Strength = 1.f;

	bool operator==(const FDANpcMemory& Other) const
	{
		return Kind == Other.Kind && Subject == Other.Subject && SimTime == Other.SimTime && Strength == Other.Strength;
	}
};

/**
 * One NPC as plain data. The server simulation holds these for every NPC in the world, alive or dead,
 * whether or not an actor represents it. Actors (later) read and write a record; they never own it.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcRecord
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	FDANpcId Id;

	/** Primary asset name of the UDANpcArchetype that sets this NPC's rules (needs, food, work). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	FName ArchetypeId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	FString DisplayName;

	/** Region the NPC lives in. Markets, rumour spread and zone tiers will key off this. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Home")
	FName HomeRegion;

	/** Where the NPC lives in the world. Used to find NPCs near players when actors are spawned later. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Home")
	FVector HomeLocation = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Needs")
	FDANeedValues Needs;

	/** Same struct and rules as player inventories. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Inventory")
	FDAInventory Inventory;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Action")
	EDANpcAction Action = EDANpcAction::Idle;

	/** Recipe being crafted while Working. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Action")
	FName CurrentRecipeId;

	/** Sim seconds left on the current timed action. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Action")
	double ActionRemainingSeconds = 0.0;

	/** Sim seconds Hunger has been at 0 without a break. Drives starvation. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Needs")
	double StarvingSeconds = 0.0;

	/** False forever once the NPC dies. Nothing in the simulation sets it back. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Life")
	bool bAlive = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Life")
	EDANpcDeathCause DeathCause = EDANpcDeathCause::None;

	/** Sim time of death, in sim seconds. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Life")
	double DeathSimTime = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Family")
	FDANpcFamily Family;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	TArray<FDANpcMemory> Memories;

	/** Set by the future proxy system while an actor stands in for this NPC near players. Not used yet. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Proxy")
	bool bHasProxyActor = false;

	bool IsAlive() const { return bAlive; }
};

/** What to create a new NPC with. Anything left empty comes from the archetype. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcSpawnParams
{
	GENERATED_BODY()

	/** Required: a UDANpcArchetype primary asset name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FName ArchetypeId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FString DisplayName;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FName HomeRegion;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FVector HomeLocation = FVector::ZeroVector;

	/** Added on top of the archetype's starting items. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	TArray<FDAItemAmount> ExtraItems;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FDANpcFamily Family;
};

/** Something that happened during a simulation step. Delegates, logs and (later) rumours are fed from these. */
UENUM(BlueprintType)
enum class EDANpcEventType : uint8
{
	Ate,
	StartedResting,
	FinishedResting,
	StartedWork,
	Crafted,
	/** The timer ended but the craft no longer fit (inputs gone, no room). Nothing changed. */
	CraftFailed,
	Died,
};

USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcEvent
{
	GENERATED_BODY()

	FDANpcEvent() = default;
	FDANpcEvent(FDANpcId InNpc, EDANpcEventType InType, double InSimTime, FName InSubject = NAME_None)
		: Npc(InNpc), Type(InType), SimTime(InSimTime), Subject(InSubject)
	{
	}

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	FDANpcId Npc;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	EDANpcEventType Type = EDANpcEventType::Ate;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	double SimTime = 0.0;

	/** Item eaten, recipe crafted, or empty. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	FName Subject;
};
