// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAInventory.h"
#include "DALootRules.generated.h"

/** Why a loot request did or did not happen. Every refused request leaves the container and the looter untouched. */
UENUM(BlueprintType)
enum class EDALootResult : uint8
{
	Success,
	/** The container does not exist (gone, never existed, or not a loot container). */
	NoContainer,
	/** The looter has no body in the world, or it is too far from the container. */
	OutOfRange,
	/** Dead characters cannot loot. */
	LooterDead,
	/** Only the victim, the killer and the killer's party may loot these remains for now. */
	NotAllowedYet,
	/** The container slot index is out of range. */
	InvalidSlot,
	/** There is nothing in that container slot. */
	EmptySlot,
	/** The looter's inventory has no room for the whole stack. */
	NotEnoughSpace,
	/** The stack would put the looter over their weight limit. */
	OverWeight,
	/** The item is not a known item definition. */
	UnknownItem,
	/** Requests are arriving faster than the server accepts them. */
	TooFrequent,
	/** Called somewhere other than the server. */
	NoAuthority,
};

/** Everything the server knows about one loot attempt, gathered from the world, so the decision itself is pure. */
struct DAGAMEPLAY_API FDALootAccessContext
{
	bool bContainerExists = false;
	/** The looter has a body (pawn) in the world. */
	bool bLooterHasBody = false;
	bool bLooterAlive = false;
	/** Squared distance from the looter's body to the container. */
	double DistanceSquared = 0.0;
	/** Furthest a looter may stand from the container. */
	double MaxRange = 0.0;
	bool bLooterIsVictim = false;
	bool bLooterIsKiller = false;
	/** The looter is in the killer's party and the party rules share the killer's window. */
	bool bLooterSharesKillerWindow = false;
	/** Server world time now, and when the victim's and killer's exclusive window ends. */
	double Now = 0.0;
	double ExclusiveUntil = 0.0;
};

/** Pure loot rules: who may loot, and moving one stack from a container into a looter's inventory. */
struct DAGAMEPLAY_API FDALootRules
{
	/** Checks, in order: container exists, looter has a body, is alive, is in range, and is allowed at this time. */
	static EDALootResult CheckAccess(const FDALootAccessContext& Context);

	/**
	 * Moves the whole stack in Container slot SlotIndex into Looter, all or nothing: on any failure both
	 * inventories are left exactly as they were. The container slot is emptied, never resized.
	 * Wear and maker's mark come along, and Event (if set) is added to the history of a marked item.
	 */
	static EDALootResult TakeSlot(const FDAItemCatalog& Catalog, FDAInventory& Container, FDAInventory& Looter, int32 SlotIndex,
		const FDAProvenanceEvent& Event = FDAProvenanceEvent());

	/**
	 * Takes every stack that fits, each one all or nothing. Returns Success if at least one stack moved,
	 * otherwise the reason the first non-empty stack could not (EmptySlot if the container was empty).
	 */
	static EDALootResult TakeAll(const FDAItemCatalog& Catalog, FDAInventory& Container, FDAInventory& Looter, int32* OutStacksTaken = nullptr,
		const FDAProvenanceEvent& Event = FDAProvenanceEvent());

	static EDALootResult FromInventoryResult(EDAInventoryResult Result);
};
