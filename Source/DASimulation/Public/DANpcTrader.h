// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"

class FDAItemCatalog;
struct FDARegionalMarket;
class FDAMarketAccount;
struct FDAMarketItemSummary;
struct FDAMarketOrder;
struct FDAMarketOrderRequest;
struct FDAMarketPlaceResult;
struct FDAMarketCollectResult;
enum class EDAMarketResult : uint8;
class UDANpcArchetype;
struct FDATraderId;

/** What one market visit did. */
struct FDANpcTradeStats
{
	int32 OrdersPlaced = 0;
	int32 OrdersCancelled = 0;
	int32 UnitsBought = 0;
	int32 UnitsSold = 0;
	int64 CoinsSpent = 0;
	int64 CoinsEarned = 0;
};

/**
 * What an NPC needs from one region's market. The world uses a port that goes through UDAMarketSubsystem (so
 * trades fire the same events players listen to); tests and tools use FDARegionalMarketPort over a bare market.
 */
class DASIMULATION_API IDANpcMarketPort
{
public:
	virtual ~IDANpcMarketPort() = default;
	virtual FDAMarketItemSummary GetItemSummary(FName ItemId) const = 0;
	virtual TArray<FDAMarketOrder> GetOrdersOf(const FDATraderId& Trader) const = 0;
	virtual EDAMarketResult CancelOrder(const FDATraderId& Trader, int64 OrderId) = 0;
	virtual FDAMarketCollectResult Collect(FDAMarketAccount& Account) = 0;
	virtual FDAMarketPlaceResult PlaceOrder(FDAMarketAccount& Account, const FDAMarketOrderRequest& Request) = 0;
	virtual int64 GetMaxUnitPrice() const = 0;
	virtual int32 GetMaxOrderQuantity() const = 0;
};

/** The port over a bare FDARegionalMarket, for tests and tools. */
class DASIMULATION_API FDARegionalMarketPort final : public IDANpcMarketPort
{
public:
	FDARegionalMarketPort(const FDAItemCatalog& InCatalog, FDARegionalMarket& InMarket) : Catalog(InCatalog), Market(InMarket) {}
	virtual FDAMarketItemSummary GetItemSummary(FName ItemId) const override;
	virtual TArray<FDAMarketOrder> GetOrdersOf(const FDATraderId& Trader) const override;
	virtual EDAMarketResult CancelOrder(const FDATraderId& Trader, int64 OrderId) override;
	virtual FDAMarketCollectResult Collect(FDAMarketAccount& Account) override;
	virtual FDAMarketPlaceResult PlaceOrder(FDAMarketAccount& Account, const FDAMarketOrderRequest& Request) override;
	virtual int64 GetMaxUnitPrice() const override;
	virtual int32 GetMaxOrderQuantity() const override;

private:
	const FDAItemCatalog& Catalog;
	FDARegionalMarket& Market;
};

/**
 * How an NPC shops: plain C++ over one region's FDARegionalMarket, so the NPC trades by exactly the rules players do
 * (same escrow, fees, tax and limits) and every trade conserves coin and items.
 *
 * One visit, in order: collect what earlier trades left waiting; for each good in the archetype's TradePolicy,
 * decide to sell the surplus above KeepStock or buy up to BuyUpTo from the book's best prices, held inside the
 * good's price band; cancel its own resting orders that no longer match the decision; place what is missing.
 * No randomness: the same market and the same NPC always give the same visit.
 */
class DASIMULATION_API FDANpcTrader
{
public:
	/** The NPC's identity on the market. Stable: derived from the NPC ID, which is never reused. */
	static FDATraderId MakeTraderId(FDANpcId Id);

	/** One market visit for Npc through Market (one region). Moves only the NPC's own inventory and coin, through the market. */
	static FDANpcTradeStats Visit(const FDAItemCatalog& Catalog, const UDANpcArchetype& Archetype, FDANpcRecord& Npc, IDANpcMarketPort& Market);

	/** The price an NPC would list Good at against these top-of-book prices (0 = no ask/bid). Never below the good's floor. */
	static int64 ChooseSellPrice(int64 BestBid, int64 BestAsk, int64 BasePrice, int32 MinSellPercent);

	/** The price an NPC would bid for Good, or 0 when the book is too dear to buy now. Never above the good's ceiling. */
	static int64 ChooseBuyPrice(int64 BestBid, int64 BestAsk, int64 BasePrice, int32 MaxBuyPercent);
};
