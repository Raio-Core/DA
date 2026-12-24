// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Merchant/DAMerchantTypes.h"
#include "Misc/Guid.h"

class FDAItemCatalog;
struct FDAInventory;

/**
 * Merchant trading as pure functions over plain data (a merchant state, a player's bag and coin), so every rule is
 * testable without a world. ADAMerchant runs them on copies and commits only on Ok.
 *
 * The rules:
 *  - Coin and goods move only between the two sides: player coin into the merchant's purse, merchant coin to the
 *    player. The merchant can never pay out more than its purse holds. The only coin source is the purse's small,
 *    capped income (FDAMerchantPurseRules); the only item source is a line's slow restock.
 *  - Every line buys below what it sells for (Validate), so selling to and buying back from one merchant always
 *    loses coin.
 *  - The client sends the unit price its screen showed; if the price is different now, nothing happens
 *    (PriceChanged). So a player never pays a price they did not see.
 *  - Plain goods (as new, no maker's mark) trade by count at the line's price. A crafted copy with a mark trades one at
 *    a time, named by its mark's InstanceId (the Copy argument), at the line's price for its quality, and keeps its mark
 *    on the shelf until it is sold on (FDAItemProvenanceRules::SoldOnByTrader). A plain request never takes a marked copy, from the bag or the shelf.
 *  - All or nothing: a trade that would not fit (bag room, weight, purse room, shelf room) changes nothing.
 *
 * The NPC-owned shops on the paused feature/shopkeepers-escorts branch follow the same rules with live prices; this
 * merchant is the first loop's stand-in until those land.
 */
struct DAGAMEPLAY_API FDAMerchantLogic
{
	/** Empty if the lines are usable, otherwise the first problem (for a log line or data validation). */
	static FString Validate(TConstArrayView<FDAMerchantLine> Lines, const FDAMerchantPurseRules& Rules);

	/** A fresh merchant from its editor lines and purse rules (stock as configured, purse at StartingCoins). */
	static FDAMerchantState MakeInitial(TConstArrayView<FDAMerchantLine> Lines, const FDAMerchantPurseRules& Rules);

	/**
	 * The player buys Count units of line LineIndex at ExpectedUnitPrice each. On Ok: the merchant's shelf loses Count,
	 * its purse gains OutTotal, Bag gains the items and PlayerCoins loses OutTotal. On anything else nothing changed.
	 */
	static EDAMerchantResult PlayerBuys(const FDAItemCatalog& Catalog, const FDAMerchantPurseRules& Rules, FDAMerchantState& Merchant,
		int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, FDAInventory& Bag, int64& PlayerCoins, int64& OutTotal, const FGuid& Copy = FGuid());

	/**
	 * The player sells Count units of line LineIndex at ExpectedUnitPrice each. On Ok: the items move from Bag to the
	 * shelf and OutTotal coin moves from the merchant's purse to PlayerCoins. PlayerCoinRoom is how much more the
	 * player's purse can take.
	 */
	static EDAMerchantResult PlayerSells(const FDAItemCatalog& Catalog, const FDAMerchantPurseRules& Rules, FDAMerchantState& Merchant,
		int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, FDAInventory& Bag, int64& PlayerCoins, int64 PlayerCoinRoom, int64& OutTotal, const FGuid& Copy = FGuid());

	/**
	 * Restocks lines and adds purse income for WorldHours that passed. Negative or zero hours do nothing. Only plain goods
	 * count towards RestockTo: a player's masterwork on the shelf is no reason to stock fewer axes.
	 */
	static void AdvanceTime(FDAMerchantState& Merchant, const FDAMerchantPurseRules& Rules, double WorldHours);

	/**
	 * Applies a saved state onto a freshly configured one. Prices, shelf limits and restock come from Current (the
	 * designer may have retuned them); stock, restock progress and the purse come from Saved. Saved stock (marks included) for an item
	 * still on the list is kept even above MaxStock (nothing is destroyed); lines added since the save keep their
	 * configured stock; items no longer on the list are dropped and counted in OutDroppedUnits.
	 */
	static void ApplySaved(FDAMerchantState& Current, const FDAMerchantState& Saved, int32& OutDroppedUnits);
};
