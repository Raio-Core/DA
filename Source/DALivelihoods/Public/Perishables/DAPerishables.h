// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemTypes.h"

struct FDAInventory;

/** Units of one item that arrived at one moment. */
struct DALIVELIHOODS_API FDAPerishableBatch
{
	FName ItemId;
	int32 Count = 0;
	/** World hours (the simulation clock) when these units were first seen in the inventory. */
	double AcquiredWorldHours = 0.0;
};

/**
 * When each unit of a perishable item in one inventory turned up, oldest first. It is not told about every add and
 * remove: Reconcile compares it with what the inventory actually holds, stamps any new units "now" and takes missing
 * units off the oldest batches (people eat and sell the oldest first). So every path that moves items (loot, market,
 * crafting, butchery, trade) is covered without hooking any of them.
 */
struct DALIVELIHOODS_API FDAPerishableLedger
{
	TArray<FDAPerishableBatch> Batches;

	/** Makes the ledger agree with HeldCount units of ItemId at NowHours. */
	void Reconcile(FName ItemId, int32 HeldCount, double NowHours);

	/** Removes and returns the number of ItemId units older than ShelfLifeHours at NowHours. */
	int32 TakeExpired(FName ItemId, double NowHours, double ShelfLifeHours);

	/** Units of ItemId the ledger is tracking. */
	int32 CountTracked(FName ItemId) const;

	/** Hours until the oldest unit of ItemId spoils, or a negative number if none is tracked. For tooltips. */
	double HoursUntilNextSpoil(FName ItemId, double NowHours, double ShelfLifeHours) const;
};

/** What one perishables pass did to an inventory. */
struct DALIVELIHOODS_API FDASpoilResult
{
	/** Units that went bad, by item. */
	TArray<FDAItemAmount> Spoiled;
	/** True if the inventory changed and must be committed. */
	bool bChanged = false;
};

struct DALIVELIHOODS_API FDAPerishables
{
	/**
	 * One pass over Inventory: reconciles the ledger with every perishable item held, and turns units older than their
	 * item's SpoilsAfterWorldHours into its SpoilsInto item (or removes them if there is none, or if the spoiled form
	 * will not fit). Works on any FDAInventory, a player's copy or an NPC's.
	 */
	static FDASpoilResult Process(const FDAItemCatalog& Catalog, FDAInventory& Inventory, FDAPerishableLedger& Ledger, double NowHours);
};
