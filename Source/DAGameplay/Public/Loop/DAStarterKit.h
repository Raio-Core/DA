// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemTypes.h"

struct FDAInventory;

/** What a brand-new character gets once, so the first ten minutes can start: a tool, some food, a little coin. */
struct DAGAMEPLAY_API FDAStarterKit
{
	/**
	 * Puts Items into Bag and Coins into PlayerCoins, all or nothing. Items the catalog does not know are skipped (a
	 * renamed preset must not block every new player). Coins are clamped to PlayerCoinRoom.
	 * Returns Success, or the reason the items would not fit (nothing changed then).
	 */
	static EDAInventoryResult Grant(const FDAItemCatalog& Catalog, TConstArrayView<FDAItemAmount> Items, int64 Coins,
		FDAInventory& Bag, int64& PlayerCoins, int64 PlayerCoinRoom);
};
