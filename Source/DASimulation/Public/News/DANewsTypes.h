// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "DANewsTypes.generated.h"

/** What a piece of news is about. New kinds go at the end: the value is saved. */
UENUM(BlueprintType)
enum class EDANewsKind : uint8
{
	None,
	/** Someone died, not by violence anyone knows of. */
	Death,
	/** Actor killed Target. */
	Killing,
	/** Actor attacked Target, who lived. */
	Assault,
	/** Actor robbed Target. */
	Robbery,
	/** Actor helped Target. */
	Kindness,
	/** A beast or raider (Subject) was put down; Magnitude counts them. */
	BeastSlain,
	/** A boss (Subject) was slain, by Actor if a player did it. */
	BossSlain,
	/** Subject's war party mustered against Subject2. */
	WarMustered,
	/** Subject beat Subject2 in battle. Magnitude = soldiers fallen. */
	BattleWon,
	/** A price was put on Target's head. Magnitude = coin. */
	BountyPosted,
	/** Actor collected the bounty on Target. Magnitude = coin. */
	BountyClaimed,
	/** Subject (an item) costs more than it did. Magnitude = price ratio (1.5 = half again). */
	PriceRise,
	/** Subject (an item) costs less than it did. Magnitude = price ratio (0.6). */
	PriceFall,
	/** A player (Target) fell, by Actor's hand if a player did it. */
	PlayerFell,
	/** Beasts (Subject) were seen near a place. Hearsay only: what it claims may not be so. */
	Sighting,
};

/** How word of it came. Faster channels lose less on the way. New values go at the end: the value is saved. */
UENUM(BlueprintType)
enum class EDANewsChannel : uint8
{
	/** Seen in this settlement. */
	Witness,
	/** Neighbour to neighbour, at walking pace. */
	WordOfMouth,
	/** Carried by traders on the road. */
	Caravan,
	/** Cried by heralds: war news, fast and fairly faithful. */
	Herald,
	/** Read off the market itself. The fastest honest signal, local only. */
	Market,
	/** Idle talk with no known source. May be wholly untrue. */
	Hearsay,
};

/** Whether a report matches the world right now. Server only: for quests that send players to check a rumour. */
UENUM(BlueprintType)
enum class EDANewsVerdict : uint8
{
	/** The report is unknown, or nothing in the world can say. */
	Unknown,
	True,
	False,
};

/**
 * One settlement's copy of one event: the shared report store the design calls settlement memory.
 * The server creates the true version once (EventId, full detail); every other settlement gets a copy that may
 * have lost detail, grown in the telling, or (rarely) turned into another story on the way. Copies of the same
 * event that disagree are kept side by side, and shown to players as contested.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANewsReport
{
	GENERATED_BODY()

	/** Identity of the original event. Every copy keeps it. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	int64 EventId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	EDANewsKind Kind = EDANewsKind::None;

	/** The settlement region that holds this copy. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FName Region;

	/** Where it happened. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FName OriginRegion;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FDAPersonRef Actor;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FDAPersonRef Target;

	/** Names as known when the news was made: "Edda Wainwright", "the Warlord". Empty = "someone". */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FString ActorLabel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FString TargetLabel;

	/** Item, enemy or faction ID, by kind. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FName Subject;

	/** The other faction of a battle. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FName Subject2;

	/** Display name of Subject when it is not a faction or region ("wolves", "Salt"). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FString SubjectLabel;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	FVector Location = FVector::ZeroVector;

	/** When it happened, in sim seconds. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	double SimTime = 0.0;

	/** When word reached this settlement, in sim seconds. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	double ArrivedSimTime = 0.0;

	/** How big: severity, count, coin or price ratio, by kind. Grows in the telling. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	float Magnitude = 1.f;

	/** How faithful this copy is to what happened, 0..1. Players see it as how sure people are. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	float Fidelity = 1.f;

	/** Settlements it passed through on the way. 0 = it happened here. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	int32 Hops = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	EDANewsChannel Channel = EDANewsChannel::Witness;

	/** How much people here still talk about it, 0..1. Fades with time; the least relevant report is dropped first. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	float Relevance = 1.f;

	/** The NPC-memory fact it came from, if any (FDANpcFact::FactId). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	int64 SourceFactId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	bool bKnowsActor = true;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	bool bKnowsPlace = true;

	/**
	 * Server truth: this copy describes something that did happen, as it happened (details may be missing).
	 * False for invented hearsay and for copies whose story turned on the way. Never send to clients.
	 */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "News")
	bool bTrue = true;

	/** A version key: copies of one event with the same key are the same story and merge. */
	uint32 GetVersionKey() const;

	bool IsSameStory(const FDANewsReport& Other) const { return EventId == Other.EventId && GetVersionKey() == Other.GetVersionKey(); }

	bool operator==(const FDANewsReport& Other) const;
};

/**
 * What a player is shown for one report: words only, never the server's truth flag. Built on the server by
 * FDANewsText and sent to the client; the UI only lays it out.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANewsView
{
	GENERATED_BODY()

	/** 0 for tavern talk that is not about a real event. */
	UPROPERTY(BlueprintReadOnly, Category = "News")
	int64 EventId = 0;

	UPROPERTY(BlueprintReadOnly, Category = "News")
	EDANewsKind Kind = EDANewsKind::None;

	UPROPERTY(BlueprintReadOnly, Category = "News")
	EDANewsChannel Channel = EDANewsChannel::Hearsay;

	/** Short line for a notice or a feed: "Killing at Greyford". */
	UPROPERTY(BlueprintReadOnly, Category = "News")
	FString Headline;

	/** The full sentence, with how sure people are worked into the words. */
	UPROPERTY(BlueprintReadOnly, Category = "News")
	FString Body;

	/** "Certain", "Likely", "Hearsay" or "Doubtful": a label for an icon or colour. */
	UPROPERTY(BlueprintReadOnly, Category = "News")
	FString ConfidenceLabel;

	/** 0..1, the same thing as a number. */
	UPROPERTY(BlueprintReadOnly, Category = "News")
	float Confidence = 0.f;

	UPROPERTY(BlueprintReadOnly, Category = "News")
	FString PlaceName;

	/** "yesterday", "about 3 days ago". */
	UPROPERTY(BlueprintReadOnly, Category = "News")
	FString WhenText;

	/** More than one version of this event is going round here. */
	UPROPERTY(BlueprintReadOnly, Category = "News")
	bool bContested = false;

	/** Sim hours since word arrived here. Sort or fade by it. */
	UPROPERTY(BlueprintReadOnly, Category = "News")
	float AgeHours = 0.f;
};
