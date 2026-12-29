// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAInventory.h"
#include "Market/DAMarketTypes.h"

/**
 * Pure logic behind the market screen: checking a typed order, overflow-safe cost, paging and text.
 * No world, widget or component is needed, so all of it is unit tested.
 *
 * Everything here is advisory. The server re-checks every order against the real region rules,
 * the real wallet and the real inventory; this only stops obviously bad requests and explains why.
 */
namespace DAUIMarketLogic
{
	/** Why a draft order cannot be placed (None = it can). */
	enum class EDraftProblem : uint8
	{
		None,
		NoRegion,
		NoItem,
		BadPrice,
		BadQuantity,
		TooExpensive,
		CannotAfford,
		NotEnoughItems,
	};

	/** What the player has typed. */
	struct DAUI_API FOrderDraft
	{
		FName ItemId;
		EDAMarketSide Side = EDAMarketSide::Buy;
		FString PriceText;
		FString QuantityText;
	};

	/** The result of checking a draft. UnitPrice, Quantity and Total are only meaningful when they parsed. */
	struct DAUI_API FDraftCheck
	{
		EDraftProblem Problem = EDraftProblem::None;
		int64 UnitPrice = 0;
		int32 Quantity = 0;
		/** UnitPrice x Quantity. Escrowed coin for a buy, gross proceeds before tax for a sell. 0 if it overflowed. */
		int64 Total = 0;

		bool IsValid() const { return Problem == EDraftProblem::None; }
	};

	/** A x B for non-negative values. False, leaving Out at 0, if the result would pass int64 range. */
	DAUI_API bool MultiplyChecked(int64 A, int64 B, int64& Out);

	/** Whole number from typed text (digits only, at most 18 of them). False on anything else, including empty text. */
	DAUI_API bool ParseWholeNumber(const FString& Text, int64& Out);

	/**
	 * Checks a draft against what the client can see. Coins is the purse, HeldCount is how many of the item the
	 * player carries. The checks run in a fixed order so the first problem is the one shown.
	 */
	DAUI_API FDraftCheck CheckDraft(const FOrderDraft& Draft, bool bHasRegion, int64 Coins, int32 HeldCount);

	DAUI_API FText ProblemText(EDraftProblem Problem);

	// ---- Paging ----

	/** Start of the next page. */
	DAUI_API int32 NextOffset(int32 Offset, int32 RowsOnPage);
	/** Start of the previous page, never below 0. PageSize is the largest page seen so far. */
	DAUI_API int32 PrevOffset(int32 Offset, int32 PageSize);
	/** A next page may exist only if this page came back full. */
	DAUI_API bool HasNextPage(int32 RowsOnPage, int32 PageSize);
	DAUI_API bool HasPrevPage(int32 Offset);

	// ---- Bags ----

	/**
	 * Merges slots holding the same item into one entry each, keeping first-seen order. Empty slots are
	 * skipped, and so are worn items: the regional market only takes goods that are as new. With bWithWorn they
	 * are kept, in an entry for each amount of wear, and every copy with a maker's mark has an entry of its own.
	 */
	DAUI_API TArray<FDAInventorySlot> AggregateHeld(TConstArrayView<FDAInventorySlot> Slots, bool bWithWorn = false);

	// ---- Text ----

	/** "Waiting: 5s, 2 x Item_Wood" or empty text when nothing waits. NameOf words one kind of goods. */
	DAUI_API FText ClaimsSummary(const FDAMarketClaims& Claims, TFunctionRef<FText(const FDAMarketClaimItem&)> NameOf);

	/** "Order placed: 3 filled, 7 resting (listing fee 2d)". */
	DAUI_API FText PlacedSummary(const FDAMarketPlaceResult& Result);

	/** "Collected 5s and 2 x Item_Wood" or "Nothing collected". */
	DAUI_API FText CollectedSummary(const FDAMarketCollectResult& Result, TFunctionRef<FText(const FDAMarketClaimItem&)> NameOf);
}
