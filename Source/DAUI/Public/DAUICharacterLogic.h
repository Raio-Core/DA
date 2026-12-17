// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAInventory.h"
#include "Items/DAEquipment.h"

/**
 * Convenience choices for the inventory and equipment screen, as pure functions so they can be tested without a world.
 * They only pick which slot to ask for. The server re-checks every request, so a wrong pick is refused, never applied.
 */
namespace DAUICharacterLogic
{
	/** First empty bag slot, or INDEX_NONE. */
	DAUI_API int32 FindEmptyBagSlot(TConstArrayView<FDAInventorySlot> Slots);

	/** How many to move when splitting a stack: half, rounded down, at least 1 when Count >= 2, otherwise 0 (nothing to split). */
	DAUI_API int32 SplitCount(int32 Count);

	/**
	 * Which gear slot to put ItemId in. Prefers an empty regular slot, then a regular slot that would be swapped,
	 * then an empty Tether slot. Never picks a Tether slot ahead of a regular one, so the item is worn rather than
	 * only tethered. INDEX_NONE if the item cannot be worn anywhere.
	 */
	DAUI_API int32 FindEquipSlot(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, const FDAEquipment& Equipment, FName ItemId);

	/** First empty Tether slot that accepts ItemId, or INDEX_NONE. Used by the "Tether" button. */
	DAUI_API int32 FindTetherSlot(const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout, const FDAEquipment& Equipment, FName ItemId);
}
