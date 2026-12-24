// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Stalls/DAStallTypes.h"

/**
 * Words and sums for the market stall screen, as pure functions so they can be tested without a world.
 * Everything here is advice: the server checks every request again.
 */
namespace DAUIStallLogic
{
	/** Why a request was refused, in a sentence. Empty for Ok. */
	DAUI_API FText ResultText(EDAStallResult Result);

	/** What just happened, for the line at the bottom of the screen. Empty for a search that went well. */
	DAUI_API FText ReceiptText(const FDAStallReceipt& Receipt, const FText& ItemName);

	/** "Iron Shield, durability 40 / 180". Just the name for things that never wear (MaxDurability 0 or less). */
	DAUI_API FText NameWithWear(const FText& Name, int32 Wear, int32 MaxDurability);

	DAUI_API FText CategoryText(EDAStallCategory Category);
	DAUI_API FText SortText(EDAStallSort Sort);

	/** What selling costs and brings in if everything sells. */
	struct DAUI_API FQuote
	{
		int64 Value = 0;
		int64 Fee = 0;
		int64 Tax = 0;
		/** Value - Tax. The fee is paid up front, so it is not taken off here. */
		int64 Takings = 0;
	};

	DAUI_API FQuote QuoteSale(const FDAStallOwnerView& Terms, int64 UnitPrice, int32 Quantity);

	/** A typed price and count. Empty OutProblem = both are good and set. */
	DAUI_API bool ParseSale(const FString& PriceText, const FString& QuantityText, int32 Held, int64& OutUnitPrice, int32& OutQuantity, FText& OutProblem);

	/** A typed count to buy from Row. */
	DAUI_API bool ParsePurchase(const FString& QuantityText, const FDAStallRow& Row, int64 Coins, int32& OutQuantity, int64& OutPrice, FText& OutProblem);

	/** "13-24 of 40". Empty when there is nothing. */
	DAUI_API FText PageText(const FDAStallPage& Page);
}
