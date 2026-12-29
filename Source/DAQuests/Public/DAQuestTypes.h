// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "DAQuestTypes.generated.h"

/** What a quest asks of the player. */
UENUM(BlueprintType)
enum class EDAQuestKind : uint8
{
	/** Bring items to an NPC who needs them. */
	Deliver,
	/** Kill a number of a kind of enemy. */
	Hunt,
	/** Walk an NPC safely to a place: they follow the player and must arrive alive. */
	Escort,
};

/** Which part of the simulation produced the quest. Kept for dialogue and debugging. */
UENUM(BlueprintType)
enum class EDAQuestReason : uint8
{
	/** An NPC is hungry and has nothing to eat. */
	Hunger,
	/** An NPC feels unsafe. */
	Safety,
	/** An NPC remembers (or has heard) of a robbery, assault or killing. */
	Grievance,
	/** A working NPC (smith, tanner, cook...) is out of an input and cannot work: a job-board supply order. */
	Work,
	/** An NPC wants to visit kin in another region but won't walk the road alone (Escort). */
	Kin,
	/** An NPC is frightened enough to leave home for good and move in with kin elsewhere (Escort). */
	Refuge,
	/** A village below healthy asks for help with what ails it (village plight, DALivelihoods): food, remedies, timber, a cull. */
	Plight,
};

UENUM(BlueprintType)
enum class EDAQuestStatus : uint8
{
	/** On the board, not taken. */
	Offered,
	Active,
	/** The objective is done; the player turns it in to be paid. */
	ReadyToTurnIn,
	Completed,
	/** Cannot be finished any more (the giver died, was fed by someone else). No penalty. */
	Failed,
	Expired,
};

/** The answer to a player's quest request. Anything but Ok left everything as it was. */
UENUM(BlueprintType)
enum class EDAQuestResult : uint8
{
	Ok,
	UnknownQuest,
	AlreadyTaken,
	TooManyActive,
	NotReady,
	MissingItems,
	/** The giver is dead, no longer needs it, cannot carry what was delivered, or can no longer afford the reward. */
	GiverUnavailable,
	/** The reward cannot be paid (the purse is full). */
	CannotPayReward,
	Expired,
	TooFrequent,
	NoAuthority,
	NoSimulation,
	/** The player is not close enough to the giver to turn in. */
	TooFarFromGiver,
	/** The escorted NPC set off with the player. */
	EscortStarted,
	/** An escort can't start: the NPC has no body out, it is already following someone, or the player already leads someone. */
	EscortUnavailable,
	/** An escort can't start until the player is standing with the NPC. */
	TooFarFromEscort,
	/** The village won't trust this player with that plea (its standing with them is too low). */
	NotTrusted,
	/** The NPC stopped following: they were left behind too long, or their body was lost. Talk to them to set off again. */
	EscortStopped,
	/** The NPC arrived safely. The reward follows, or waits in the log if the purse is full. */
	EscortArrived,
};

/** Where a player's escort stands, for the HUD and the quest log. */
UENUM(BlueprintType)
enum class EDAEscortStage : uint8
{
	/** Accepted but not walking: talk to the NPC to set off (also after they stopped following). */
	NotStarted,
	/** The NPC is walking after the player. */
	Following,
	/** The player got too far ahead: the NPC stands and waits for them to come back. */
	Waiting,
};

/**
 * One quest, as the server holds it: on the board (Offered) or in a player's log. The rules for what counts as
 * progress and completion are in FDAQuestLogic; nothing here is writable from a client.
 */
USTRUCT(BlueprintType)
struct DAQUESTS_API FDAQuest
{
	GENERATED_BODY()

	/** Unique per world, never reused. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	int64 QuestId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	EDAQuestKind Kind = EDAQuestKind::Hunt;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	EDAQuestReason Reason = EDAQuestReason::Grievance;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	EDAQuestStatus Status = EDAQuestStatus::Offered;

	/** The NPC who wants it done. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	FDANpcId Giver;

	/** The giver's home region: the board this quest is on. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	FName Region;

	// ---- Deliver ----
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Deliver")
	FName ItemId;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Deliver")
	int32 ItemCount = 0;

	// ---- Hunt ----
	/** Any of these enemy IDs counts. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Hunt")
	TArray<FName> TargetEnemyIds;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Hunt")
	int32 KillsRequired = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Hunt")
	int32 Progress = 0;

	// ---- Escort ----
	/** Where the NPC wants to go: the region ... */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Escort")
	FName DestinationRegion;

	/** ... and the spot (their kin's door). The escort ends when the NPC is within EscortArriveRadiusCm of it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Escort")
	FVector DestinationLocation = FVector::ZeroVector;

	/** Who they are going to. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Escort")
	FDANpcId DestinationNpc;

	/** The NPC has set off with the player at least once. Giving the escort up after that can cost coin (EscortAbandonPenaltyPercent). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest|Escort")
	bool bEscortSetOff = false;

	/** Paid out of the giver's own purse: taken from them when a player accepts, given back if the quest ends unpaid. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	int64 RewardCoins = 0;

	/** The simulation fact that prompted a Grievance quest, 0 otherwise. Lets dialogue refer to the same story. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	int64 SourceFactId = 0;

	/** Higher is more pressing. Decides which offers make the board. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	float Priority = 0.f;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	double CreatedSimTime = 0.0;

	/** Sim time after which the quest is gone. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Quest")
	double ExpiresSimTime = 0.0;
};

/** What a player's client is allowed to know about one quest. Text is built on the server from fixed templates. */
USTRUCT(BlueprintType)
struct DAQUESTS_API FDAQuestView
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int64 QuestId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	EDAQuestKind Kind = EDAQuestKind::Hunt;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	EDAQuestStatus Status = EDAQuestStatus::Offered;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FString Title;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FString Description;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FString GiverName;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	FName Region;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 Progress = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int32 Required = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	int64 RewardCoins = 0;

	/** Sim hours left before it expires. */
	UPROPERTY(BlueprintReadOnly, Category = "Quest")
	float SimHoursLeft = 0.f;

	/** Escort: where to take them, for a map marker or compass. Zero for other kinds. */
	UPROPERTY(BlueprintReadOnly, Category = "Quest|Escort")
	FVector DestinationLocation = FVector::ZeroVector;

	/** Escort: the place's name, "the Great Marsh". */
	UPROPERTY(BlueprintReadOnly, Category = "Quest|Escort")
	FString DestinationName;

	/** Escort: who is walked, so the HUD can point at their body when it is on this machine. */
	UPROPERTY(BlueprintReadOnly, Category = "Quest|Escort")
	FDANpcId EscortedNpc;

	/** Escort: where they were when this view was made, for when their body is not on this machine. */
	UPROPERTY(BlueprintReadOnly, Category = "Quest|Escort")
	FVector EscortedLocation = FVector::ZeroVector;

	/** Escort: Progress and Required are the percent of the way walked while Following or Waiting. */
	UPROPERTY(BlueprintReadOnly, Category = "Quest|Escort")
	EDAEscortStage EscortStage = EDAEscortStage::NotStarted;

	/** Coin the player would pay the giver for giving this up now. 0 = nothing. */
	UPROPERTY(BlueprintReadOnly, Category = "Quest|Escort")
	int64 AbandonPenalty = 0;
};
