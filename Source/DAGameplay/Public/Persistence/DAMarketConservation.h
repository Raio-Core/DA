// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Persistence/DASaveRecords.h"

struct FDARegionalMarket;

/**
 * Conservation checks for saved markets: the coin and items held by open orders and waiting in claims must add up
 * to exactly what the save says. Used when saving (to write the ledger) and when loading (to refuse a market whose
 * orders, claims and ledger disagree, which means the file was damaged or edited by hand).
 */
struct DAGAMEPLAY_API FDAMarketConservation
{
	/**
	 * Sums escrow and claims. Fails (rather than wrapping) if any total would overflow, or if a count or amount is
	 * negative. Item lists in the result are sorted by item ID.
	 */
	static bool ComputeLedger(TConstArrayView<FDAMarketOrder> Orders, TConstArrayView<FDAMarketClaimsEntry> Claims, FDAMarketLedger& OutLedger, FString* OutError = nullptr);

	/** Exact comparison. Item lists must be sorted (ComputeLedger output, or a decoded save). */
	static bool LedgersMatch(const FDAMarketLedger& Expected, const FDAMarketLedger& Actual, FString* OutError = nullptr);

	/** Recomputes the ledger from the record's orders and claims and compares it with the saved one. */
	static bool VerifyRecord(const FDAMarketSaveRecord& Record, FString* OutError = nullptr);

	/** Checks a live market holds exactly the escrow and claims the record says, item by item. */
	static bool VerifyMarketAgainstRecord(const FDARegionalMarket& Market, const FDAMarketSaveRecord& Record, FString* OutError = nullptr);
};
