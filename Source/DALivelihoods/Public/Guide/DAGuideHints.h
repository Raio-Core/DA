// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataTable.h"
#include "DAGuideHints.generated.h"

/**
 * Things that happen once to a new player and are worth a word. The number is the bit in the saved record: add new ones
 * before Count and never reorder.
 */
UENUM(BlueprintType)
enum class EDAGuideEvent : uint8
{
	/** Their first moments in the world. */
	Woke,
	ReachedTown,
	/** A gathering node gave its yield. */
	Harvested,
	Crafted,
	/** They wield a weapon other than the one they started with. */
	WeaponEquipped,
	DungeonSeen,
	HostileSeen,
	/** They killed, or helped kill, something that would have killed them. */
	HostileKilled,
	/** A merchant, a shopkeeper or the market paid them for goods. */
	Sold,
	Count UMETA(Hidden),
};

/** One row of the hint table: what is said when Event first happens, and how townspeople point a player towards it. */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAGuideHintRow : public FTableRowBase
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint")
	EDAGuideEvent Event = EDAGuideEvent::Woke;

	/**
	 * One line on the HUD once Event has happened. Empty = nothing is shown. {Interact}, {Character}, {Market}, {Map},
	 * {Bounties}, {Quests} and {Hirelings} become the keys the player has bound.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint")
	FText Text;

	/** How long it stays if the player does not dismiss it. 0 = until they do. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint", meta = (ClampMin = "0.0", Units = "s"))
	float Seconds = 10.f;

	/** A hint with a higher number goes in front of one already showing, which comes back afterwards. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hint")
	int32 Priority = 0;

	/** Place in the loop heralds and trainers lead a player through, lowest first. 0 = they never mention it. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Townspeople", meta = (ClampMin = "0"))
	int32 LoopOrder = 0;

	/** What a herald says while this is the next thing the player has not done. Empty = the usual words. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Townspeople")
	FText HeraldLine;

	/** The same for a trainer. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Townspeople")
	FText TrainerLine;
};

/** Rules over the record of what has happened (bit N = event N), and loading the table. Pure but for LoadTable. */
struct DALIVELIHOODS_API FDAGuideHints
{
	static constexpr uint16 Bit(EDAGuideEvent Event) { return static_cast<uint16>(1u << static_cast<uint8>(Event)); }

	static bool Has(uint16 Events, EDAGuideEvent Event) { return (Events & Bit(Event)) != 0; }

	/** Drops bits that are not events, from a damaged or newer save. */
	static uint16 Sanitize(uint16 Events);

	/** What a player whose save has guide progress but no record of events (version 1) must already have done. */
	static uint16 FromProgress(uint8 Progress);

	/** The first row of the loop that is neither in Events nor in Unreachable, or null when there is none left. */
	static const FDAGuideHintRow* NextInLoop(TConstArrayView<const FDAGuideHintRow*> Rows, uint16 Events, uint16 Unreachable);

	/** True if Target is within MaxDistance and HalfAngle (degrees) of where someone at Eyes looks. Knows nothing of walls. */
	static bool IsInView(const FVector& Eyes, const FVector& Look, const FVector& Target, float MaxDistance, float HalfAngle);

	/** The table from UDAGuideSettings, or one made from GuideHints.json. Null, with an error logged, if neither loads. */
	static UDataTable* LoadTable(UObject* Outer);

	/** A table made from GuideHints.json. OutProblems gets what was wrong with it. Null if the file cannot be read. */
	static UDataTable* LoadShippedTable(UObject* Outer, TArray<FString>& OutProblems);
};
