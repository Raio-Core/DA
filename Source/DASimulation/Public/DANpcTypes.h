// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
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
	/**
	 * Crafting CurrentRecipeId from the shared recipes (inputs are taken when the timer ends), or, with no recipe, a
	 * block of shift work at the work spot.
	 */
	Working,
};

/**
 * What an NPC's daily routine has them doing this hour (see DANpcRoutine.h). It decides which EDANpcAction they pick
 * and where their body goes. Eating itself still happens through needs and what they carry.
 */
UENUM(BlueprintType)
enum class EDANpcRoutineActivity : uint8
{
	/** No routine: needs and shift hours alone decide. */
	None UMETA(Hidden),
	Sleep,
	/** Their trade: crafting, shift work, or free for farm jobs. */
	Work,
	EatAtHome,
	EatAtTavern,
	/** Drink and company, after the day's work. */
	Tavern,
	Pray,
	/** A feast or gathering the whole town holds. */
	Festival,
	/** Their own time: strolling, the market, farm jobs. */
	Free,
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
 * Someone a fact can be about: an NPC, or a player by persistent character ID. Players are referenced by ID,
 * never by actor or controller, so memories and rumours outlive logins. Until the save system assigns
 * character IDs, server code may pass any stable positive number for a player.
 */
UENUM(BlueprintType)
enum class EDAPersonKind : uint8
{
	None,
	Npc,
	Player,
};

USTRUCT(BlueprintType)
struct DASIMULATION_API FDAPersonRef
{
	GENERATED_BODY()

	FDAPersonRef() = default;
	FDAPersonRef(EDAPersonKind InKind, int64 InId)
		: Kind(InKind != EDAPersonKind::None && InId > 0 ? InKind : EDAPersonKind::None)
		, Id(InKind != EDAPersonKind::None && InId > 0 ? InId : 0)
	{
	}

	static FDAPersonRef FromNpc(FDANpcId NpcId) { return FDAPersonRef(EDAPersonKind::Npc, NpcId.Value); }
	static FDAPersonRef FromPlayer(int64 PlayerId) { return FDAPersonRef(EDAPersonKind::Player, PlayerId); }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Memory")
	EDAPersonKind Kind = EDAPersonKind::None;

	/** NPC ID or persistent player character ID. 0 when Kind is None. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Memory")
	int64 Id = 0;

	bool IsValid() const { return Kind != EDAPersonKind::None && Id > 0; }
	bool IsNpc() const { return Kind == EDAPersonKind::Npc && Id > 0; }
	bool IsPlayer() const { return Kind == EDAPersonKind::Player && Id > 0; }
	/** The NPC ID, or an invalid ID when this is not an NPC. */
	FDANpcId AsNpc() const { return IsNpc() ? FDANpcId(Id) : FDANpcId(); }

	bool operator==(const FDAPersonRef& Other) const { return Kind == Other.Kind && Id == Other.Id; }
	bool operator!=(const FDAPersonRef& Other) const { return !(*this == Other); }

	friend uint32 GetTypeHash(const FDAPersonRef& Ref) { return HashCombine(GetTypeHash(static_cast<uint8>(Ref.Kind)), GetTypeHash(Ref.Id)); }
};

/** How one NPC is related to another. */
UENUM(BlueprintType)
enum class EDAKinship : uint8
{
	None,
	Parent,
	Child,
	Spouse,
	/** A spouse who died before the NPC remarried. */
	FormerSpouse,
	Sibling,
};

/**
 * Family links, by NPC ID. Links are two-way and are only made through FDANpcSimulation's Link functions
 * (or AddNpc, which uses them), so both records always agree. Death never removes a link: a dead parent
 * stays a parent, and relatives keep remembering them.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcFamily
{
	GENERATED_BODY()

	static constexpr int32 MaxParents = 2;

	/** Up to two parents. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Family")
	TArray<FDANpcId> Parents;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Family")
	FDANpcId Spouse;

	/** Spouses who died before this NPC remarried. Kept so the NPC still counts them as family. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Family")
	TArray<FDANpcId> FormerSpouses;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Family")
	TArray<FDANpcId> Children;

	/** Siblings linked directly. NPCs that share a parent are siblings too, without a link here. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Family")
	TArray<FDANpcId> Siblings;

	bool operator==(const FDANpcFamily& Other) const
	{
		return Parents == Other.Parents && Spouse == Other.Spouse && FormerSpouses == Other.FormerSpouses
			&& Children == Other.Children && Siblings == Other.Siblings;
	}
};

/** What kind of thing happened. Rumour can escalate some kinds (see FDANpcRumourRules::DistortionChance). */
UENUM(BlueprintType)
enum class EDAFactKind : uint8
{
	None,
	/** Someone died, cause unknown or not violent (starvation, old age). */
	Died,
	/** Actor killed Target. */
	Killed,
	/** Actor attacked Target, who lived. */
	Assaulted,
	/** Actor stole from Target. */
	Robbed,
	/** Actor helped Target. */
	Helped,
	/** Actor and Target traded fairly. */
	Traded,
	/** Actor was locked up in jail (a lesser crime). Target is empty. */
	Jailed,
	/** Actor was sent to prison (a serious crime). Target is empty. */
	Imprisoned,
	/** Actor left Target's village to its trouble: walked past its pleas, or took one and dropped it. Target may be empty. */
	Abandoned,
	/** Actor sold Target's village what it needed in its trouble, at a gouging price. Target may be empty. */
	Profiteered,
};

/**
 * Something that happened, as a person might tell it. The server creates the true version once (FactId,
 * full detail); every memory and rumour of it is a copy that may have lost or bent details along the way.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcFact
{
	GENERATED_BODY()

	/** Identity of the original event. Every copy, however garbled, keeps it, so the same story heard twice merges. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	int64 FactId = 0;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Memory")
	EDAFactKind Kind = EDAFactKind::None;

	/** Who did it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Memory")
	FDAPersonRef Actor;

	/** Who it was done to (or who died). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Memory")
	FDAPersonRef Target;

	/** Region it happened in. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Memory")
	FName Region;

	/** Where it happened. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Memory")
	FVector Location = FVector::ZeroVector;

	/** When it happened, in sim seconds. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Memory")
	double SimTime = 0.0;

	/** How bad or how big: wounds, value stolen. 1 is ordinary. Rumour tends to exaggerate it. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Memory", meta = (ClampMin = "0.0"))
	float Severity = 1.f;

	bool operator==(const FDANpcFact& Other) const
	{
		return FactId == Other.FactId && Kind == Other.Kind && Actor == Other.Actor && Target == Other.Target
			&& Region == Other.Region && Location == Other.Location && SimTime == Other.SimTime && Severity == Other.Severity;
	}
};

/** How an NPC came to know something. Everything but Rumour is first-hand. */
UENUM(BlueprintType)
enum class EDAMemorySource : uint8
{
	/** Saw it happen. */
	Witnessed,
	/** Was the actor or target. */
	Involved,
	/** A relative died: they know of the death, not necessarily how it happened. */
	Family,
	/** Heard it from another NPC. */
	Rumour,
};

/**
 * One thing an NPC remembers: a copy of a fact, how they learned it, how sure they are and how much it
 * still matters to them. Written by FDANpcSocialSystem; the rules are in FDANpcMemoryBank (DANpcMemory.h).
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcMemory
{
	GENERATED_BODY()

	/** What they believe happened. Unknown details are cleared (see the bKnows flags). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	FDANpcFact Fact;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	EDAMemorySource Source = EDAMemorySource::Witnessed;

	/** How many retellings away from a first-hand account. 0 = first-hand. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	int32 Hops = 0;

	/** Who told them, for rumours. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	FDANpcId ToldBy;

	/** How sure they are it is true, 0..1. Drops with every hop; corroboration raises it, never above the rumour cap. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	float Confidence = 1.f;

	/** How much it still matters to them, 0..1. Fades over sim time; the least salient memory is forgotten first. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	float Salience = 1.f;

	/** Sim time they learned it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	double LearnedSimTime = 0.0;

	/** They won't retell it before this sim time, so a story doesn't race through a town in one tick. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	double NextRetellSimTime = 0.0;

	/** +/- sim seconds of doubt about Fact.SimTime. 0 = exact. Grows with each hop. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	double TimeUncertaintySeconds = 0.0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	bool bKnowsActor = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	bool bKnowsTarget = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	bool bKnowsRegion = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	bool bKnowsLocation = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	bool bKnowsSeverity = true;

	/**
	 * Server-side truth for debugging and tests: a retelling changed what happened (not only lost detail).
	 * Never send this to clients or use it in gameplay rules: NPCs can't tell their own rumours are wrong.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	bool bDistorted = false;

	bool IsFirstHand() const { return Source != EDAMemorySource::Rumour; }

	/** True when they believe Person was the actor. */
	bool BelievesActor(const FDAPersonRef& Person) const { return bKnowsActor && Person.IsValid() && Fact.Actor == Person; }
	/** True when they believe Person was the target. */
	bool BelievesTarget(const FDAPersonRef& Person) const { return bKnowsTarget && Person.IsValid() && Fact.Target == Person; }

	bool operator==(const FDANpcMemory& Other) const
	{
		return Fact == Other.Fact && Source == Other.Source && Hops == Other.Hops && ToldBy == Other.ToldBy
			&& Confidence == Other.Confidence && Salience == Other.Salience && LearnedSimTime == Other.LearnedSimTime
			&& NextRetellSimTime == Other.NextRetellSimTime && TimeUncertaintySeconds == Other.TimeUncertaintySeconds
			&& bKnowsActor == Other.bKnowsActor && bKnowsTarget == Other.bKnowsTarget && bKnowsRegion == Other.bKnowsRegion
			&& bKnowsLocation == Other.bKnowsLocation && bKnowsSeverity == Other.bKnowsSeverity && bDistorted == Other.bDistorted;
	}
};

/** Used to pick given names from a culture's lists, and by surname rules that follow the mother or father. */
UENUM(BlueprintType)
enum class EDANpcSex : uint8
{
	Female,
	Male,
};

/** How far an NPC has risen in their trade. Shown in their title ("master tanner"); nothing earns it yet. */
UENUM(BlueprintType)
enum class EDANpcStanding : uint8
{
	Common,
	Journeyman,
	Master,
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

	/** Full name as shown on a nameplate: GivenName and FamilyName. For a readable title see FDANpcNaming::MakeTitle. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	FString DisplayName;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Identity")
	FString GivenName;

	/** Handed down through the family links (see FDANpcNaming). May be empty for a name given in full by code. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Identity")
	FString FamilyName;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Identity")
	EDANpcSex Sex = EDANpcSex::Female;

	/** The culture and allegiance the NPC was born into, copied from the archetype. None = no faction. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Identity")
	FName FactionId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Identity")
	EDANpcStanding Standing = EDANpcStanding::Common;

	/** Region the NPC lives in. Markets, rumour spread and zone tiers will key off this. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Home")
	FName HomeRegion;

	/** Where the NPC lives in the world. Used to find NPCs near players when actors are spawned later. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Home")
	FVector HomeLocation = FVector::ZeroVector;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Needs")
	FDANeedValues Needs;

	/** The NPC's own coin, kept like a player's purse. Only moved by market trades. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Inventory")
	int64 Coins = 0;

	/** Sim time of the NPC's next market visit, in sim seconds. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Inventory")
	double NextTradeSimTime = 0.0;

	/** Same struct and rules as player inventories. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Inventory")
	FDAInventory Inventory;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Action")
	EDANpcAction Action = EDANpcAction::Idle;

	/**
	 * What their daily routine has them doing now. Worked out again every step from the clock, so it is not saved; None
	 * for the dead, before the first step, and for NPCs without a routine.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Action")
	EDANpcRoutineActivity Activity = EDANpcRoutineActivity::None;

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

	/** What this NPC remembers, at most FDANpcMemoryRules::Capacity entries. Frozen at death. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Memory")
	TArray<FDANpcMemory> Memories;

	/** Set by the future proxy system while an actor stands in for this NPC near players. Not used yet. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC|Proxy")
	bool bHasProxyActor = false;

	bool IsAlive() const { return bAlive; }

	/** Idle, and not at a meal, the tavern, prayer or a feast: free to take a farm job. */
	bool IsFreeForJobs() const
	{
		return Action == EDANpcAction::Idle
			&& (Activity == EDANpcRoutineActivity::None || Activity == EDANpcRoutineActivity::Work || Activity == EDANpcRoutineActivity::Free);
	}
};

/** What to create a new NPC with. Anything left empty comes from the archetype. */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcSpawnParams
{
	GENERATED_BODY()

	/** Required: a UDANpcArchetype primary asset name. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FName ArchetypeId;

	/**
	 * Leave empty to have a name generated from the archetype's faction (see FDANpcNaming). If set, it is used
	 * as the full name as written, and split at the last space into given and family name.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FString DisplayName;

	/** True picks the sex from the world seed; false uses Sex. Only matters for generated names. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Identity")
	bool bRandomSex = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Identity", meta = (EditCondition = "!bRandomSex"))
	EDANpcSex Sex = EDANpcSex::Female;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC|Identity")
	EDANpcStanding Standing = EDANpcStanding::Common;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FName HomeRegion;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FVector HomeLocation = FVector::ZeroVector;

	/**
	 * A routine of their own from Project Settings > DarkAge NPCs. None = by archetype and preset. Kept by
	 * UDANpcSimulationSubsystem::AddNpc; the bare FDANpcSimulation ignores it.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FName RoutineId;

	/** Added on top of the archetype's starting items. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	TArray<FDAItemAmount> ExtraItems;

	/** Links to existing NPCs, made two-way by AddNpc. Links to unknown IDs or that break a family rule are dropped. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC")
	FDANpcFamily Family;
};

/** Something that happened during a simulation step. Delegates, logs and memories are fed from these. */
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
	/** A block of shift work ended (work with nothing to craft). Subject is empty. */
	FinishedShift,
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

	/** Died: who killed them, if anyone is known to have. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	FDAPersonRef Instigator;

	/** Died: where it happened (the NPC's home unless the killer's code said otherwise). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "NPC")
	FVector Location = FVector::ZeroVector;
};
