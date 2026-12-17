// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAInventory.h"
#include "Persistence/DASaveRecords.h"

/**
 * Pure rules for turning saved player data back into live state. No actor or world, so tests and the NPC
 * simulation can use them directly.
 */
struct DAGAMEPLAY_API FDAPersistenceRules
{
	/**
	 * Replaces Inventory's contents with SavedSlots, keeping Inventory's slot count and weight limit.
	 *
	 * Nothing saved is ever dropped:
	 *  - Each saved slot goes back to the same index if it fits.
	 *  - Stacks above the item's current max stack, and slots beyond the current slot count, are re-added
	 *    through the normal stacking rules.
	 *  - Items whose definition no longer exists are kept as they are, by item ID, so restoring the asset later
	 *    brings them back.
	 *  - The weight limit is not applied: a lowered limit never deletes items, it only stops new ones going in.
	 * If anything still does not fit, Inventory is left unchanged and NotEnoughSpace is returned. The caller
	 * must then keep the save untouched (see UDAPersistenceSubsystem: such a player is blocked, never saved).
	 */
	static EDAInventoryResult RestoreInventory(FDAInventory& Inventory, TConstArrayView<FDAInventorySlot> SavedSlots, const FDAItemCatalog& Catalog);

	/** Checks a decoded player record is usable: key matches, coin in range, slots well formed. */
	static bool ValidatePlayerRecord(const FDAPlayerSaveRecord& Record, const FString& ExpectedKey, FString* OutError = nullptr);
};
