// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Shops/DAShopTypes.h"

/**
 * Words for the trade section of the talk window, as pure functions so they can be tested without a world. The server
 * already priced and decided everything; this only says it.
 */
namespace DAUIShopLogic
{
	/** What went wrong (or right) with a shop request, in a sentence. */
	DAUI_API FText Result(EDAShopResult Result);

	/** "Open 6:00 to 21:00", "Open day and night" or, when shut, "Shut. Opens at 6:00". Hours are world hours. */
	DAUI_API FText Hours(const FDAShopView& View);

	/** "06:30" for 6.5. Wraps past 24. */
	DAUI_API FText Clock(float Hour);

	/** The line for what they sell: "12 for sale, 14 each", or empty when none is for sale. */
	DAUI_API FText ForSale(const FDAShopEntry& Entry);

	/** The line for what they buy: "Wants 6, pays 5 each (you have 3)", or empty when they want none. */
	DAUI_API FText Wanted(const FDAShopEntry& Entry);

	/**
	 * What a won haggle told the player about this line, or empty: "Worth 12 here (market). Dearer after 3 more. Fetches
	 * 18 in Highmoor." Information only: the prices on the line are the same for every customer.
	 */
	DAUI_API FText Intel(const FDAShopEntry& Entry);

	/** The player can press Buy: something for sale, the shop open, and a price to cap the request at. */
	DAUI_API bool CanBuy(const FDAShopView& View, const FDAShopEntry& Entry);

	/** The player can press Sell: they carry one, the shop wants one and can pay for it. */
	DAUI_API bool CanSell(const FDAShopView& View, const FDAShopEntry& Entry);

	/** The same for one marked copy: from CopiesForSale when buying, from PlayerCopies when selling. */
	DAUI_API bool CanTradeCopy(const FDAShopView& View, const FDAShopCopy& Copy, bool bBuying);
}
