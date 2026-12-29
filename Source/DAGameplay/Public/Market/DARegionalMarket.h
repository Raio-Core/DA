// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAItemTypes.h"
#include "Market/DAMarketTypes.h"
#include "DARegionalMarket.generated.h"

class FDAMarketAccount;
struct FDAMarketSaveRecord;

/** Open orders for one item in one region, as order IDs sorted best first. */
USTRUCT()
struct DAGAMEPLAY_API FDAMarketItemBook
{
	GENERATED_BODY()

	/** Highest price first; equal prices in the order they were placed. */
	UPROPERTY(SaveGame)
	TArray<int64> Bids;

	/** Lowest price first; equal prices in the order they were placed. */
	UPROPERTY(SaveGame)
	TArray<int64> Asks;

	UPROPERTY(SaveGame)
	int64 LastTradePrice = 0;

	UPROPERTY(SaveGame)
	int64 TradedQuantity = 0;
};

/**
 * One region's market as plain data: order books for every item, the escrow they hold, and the claims
 * (proceeds, bought items, refunds) waiting for traders to collect.
 *
 * Rules:
 *  - Limit orders only, good until cancelled. Price/time priority: best price first, then earliest.
 *  - An incoming order trades against resting orders at the resting order's price, as far as its limit
 *    allows; partial fills are normal and any remainder rests on the book.
 *  - Placing an order escrows its goods at once: a sell order takes the items, a buy order takes
 *    UnitPrice x Quantity coin, both plus any listing fee. All or nothing.
 *  - Trades and cancels never touch accounts; they credit claims, which a trader collects. So a trade
 *    settles even if the other side is offline, has full bags or is an NPC that is not loaded.
 *  - An order that would trade against its owner's own resting order is rejected.
 *  - Listing fees and sales tax leave the economy (tracked for reporting).
 *
 * No actor, world or UObject is needed. UDAMarketSubsystem holds one per region on the server; the
 * NPC simulation and tests can call it directly. Server only.
 */
USTRUCT()
struct DAGAMEPLAY_API FDARegionalMarket
{
	GENERATED_BODY()

	/** Hard caps, applied over the region's tuning, so coin sums can never overflow. */
	static constexpr int64 HardMaxUnitPrice = 1000000000LL; // 10^9
	static constexpr int32 HardMaxQuantity = 1000000;        // matches FDAInventory::MaxRequestCount
	static constexpr int32 MaxSummaryDepth = 10;
	static constexpr int32 MaxListingsPerQuery = 50;

	void Initialize(FName InRegionId, const FDAMarketTuning& InTuning);

	FName GetRegionId() const { return RegionId; }
	const FDAMarketTuning& GetTuning() const { return Tuning; }
	void SetTuning(const FDAMarketTuning& InTuning) { Tuning = InTuning; }

	// ---- Trading (server only) ----

	/**
	 * Validates the request, escrows goods and fee from Account, matches against the book and rests
	 * any remainder. On failure nothing changes. Every trade made is appended to OutFills if given.
	 */
	FDAMarketPlaceResult PlaceOrder(const FDAItemCatalog& Catalog, FDAMarketAccount& Account, const FDAMarketOrderRequest& Request, TArray<FDAMarketFill>* OutFills = nullptr);

	/** Cancels an open order. Its escrow (remaining items, or remaining coin) goes to the owner's claims. */
	EDAMarketResult CancelOrder(const FDATraderId& Trader, int64 OrderId);

	/** Moves as much of the trader's claims into Account as fits. The rest keeps waiting. */
	FDAMarketCollectResult Collect(FDAMarketAccount& Account);

	// ---- Queries ----

	const FDAMarketOrder* FindOrder(int64 OrderId) const { return Orders.Find(OrderId); }
	int32 NumOpenOrders() const { return Orders.Num(); }
	int32 NumOrdersOf(const FDATraderId& Trader) const;

	/** The trader's open orders, oldest first. */
	TArray<FDAMarketOrder> GetOrdersOf(const FDATraderId& Trader) const;

	const FDAMarketClaims* FindClaims(const FDATraderId& Trader) const { return Claims.Find(Trader); }

	/** Aggregated top Depth price levels each side (clamped to MaxSummaryDepth). Never names owners. */
	FDAMarketItemSummary GetItemSummary(FName ItemId, int32 Depth) const;

	/** Items with a book here, sorted by ID for stable paging. Count is clamped to MaxListingsPerQuery. */
	TArray<FDAMarketListing> GetListings(int32 Offset, int32 Count) const;

	int64 GetListingFeesCollected() const { return ListingFeesCollected; }
	int64 GetSalesTaxCollected() const { return SalesTaxCollected; }

	/** Coin held in escrow by open buy orders. */
	int64 GetEscrowedCoins() const;
	/** Coin waiting in every trader's claims (proceeds and refunds not yet collected). */
	int64 GetClaimedCoins() const;
	/** Items of ItemId held in escrow by open sell orders. */
	int64 GetEscrowedItems(FName ItemId) const;

	// ---- Fees ----

	/** floor(Value x BasisPoints / 10000), without overflowing for any Value up to int64 max / 10000. */
	static int64 BasisPointsOf(int64 Value, int32 BasisPoints);
	int64 ComputeListingFee(int64 RestingValue) const;
	int64 ComputeSalesTax(int64 SaleValue) const;

	int64 GetMaxUnitPrice() const;
	int32 GetMaxOrderQuantity() const;

	// ---- Maintenance ----

	/** Rebuilds the per-trader index from Orders. Call after loading saved data. */
	void RebuildIndexes();

	/** Checks books, index and escrow agree. For tests and debug commands. */
	bool CheckInvariants(FString* OutError = nullptr) const;

	// ---- Saving (Persistence/DAMarketPersistence.cpp) ----

	/**
	 * Copies the market into Record: open orders by placement order, waiting claims, per-item trade stats, ID
	 * counters, fee totals, and a conservation ledger of the escrow and claims written.
	 * Orders and claims owned by an ID that is not persistable (a player's per-session fallback ID) are left out
	 * and counted, so nothing keyed by an unstable ID reaches disk. Books are not written; they are rebuilt.
	 * Returns false (and writes nothing useful) if the ledger totals would overflow int64.
	 */
	bool ExportSaveRecord(FDAMarketSaveRecord& Record, int32* OutSkippedOrders = nullptr, int32* OutSkippedClaims = nullptr, FString* OutError = nullptr) const;

	/**
	 * Builds a market from Record into OutMarket, all or nothing. Refuses records with bad fields, duplicate IDs,
	 * counters behind the data, a crossed book, or escrow and claims that do not match the saved ledger.
	 * Tuning is passed in (from the region asset), not saved.
	 */
	static bool ImportSaveRecord(const FDAMarketSaveRecord& Record, const FDAMarketTuning& InTuning, FDARegionalMarket& OutMarket, FString* OutError = nullptr);

private:
	struct FPlannedFill
	{
		int64 RestingOrderId = 0;
		int32 Quantity = 0;
		int64 UnitPrice = 0;
	};

	EDAMarketResult ValidateRequest(const FDAItemCatalog& Catalog, const FDATraderId& Trader, const FDAMarketOrderRequest& Request) const;

	/** Walks the opposite side without changing anything. Fails with SelfTrade if it meets the trader's own order. */
	EDAMarketResult PlanMatches(const FDATraderId& Trader, const FDAMarketOrderRequest& Request, TArray<FPlannedFill>& OutPlan, int32& OutFilled) const;

	/** Takes the escrow and fee from Account, all or nothing. */
	static EDAMarketResult TakeEscrow(FDAMarketAccount& Account, const FDAMarketOrderRequest& Request, int64 Fee, TArray<FDAItemProvenance>& OutMarks);

	void InsertIntoBook(const FDAMarketOrder& Order);
	void RemoveFromBook(const FDAMarketOrder& Order);
	void RemoveOrder(int64 OrderId);

	FDAMarketClaims& ClaimsFor(const FDATraderId& Trader) { return Claims.FindOrAdd(Trader); }

	UPROPERTY(SaveGame)
	FName RegionId;

	UPROPERTY(SaveGame)
	FDAMarketTuning Tuning;

	UPROPERTY(SaveGame)
	TMap<int64, FDAMarketOrder> Orders;

	UPROPERTY(SaveGame)
	TMap<FName, FDAMarketItemBook> Books;

	UPROPERTY(SaveGame)
	TMap<FDATraderId, FDAMarketClaims> Claims;

	UPROPERTY(SaveGame)
	int64 NextOrderId = 1;

	UPROPERTY(SaveGame)
	int64 NextSequence = 1;

	UPROPERTY(SaveGame)
	int64 ListingFeesCollected = 0;

	UPROPERTY(SaveGame)
	int64 SalesTaxCollected = 0;

	/** Derived from Orders; rebuilt by RebuildIndexes. Order IDs in placement order. */
	TMap<FDATraderId, TArray<int64>> OrdersByTrader;
};
