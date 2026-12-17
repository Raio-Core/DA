// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"

class FDAItemCatalog;
struct FDARegionalMarket;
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

	/** One market visit for Npc in Market. Moves only the NPC's own inventory and coin, through the market. */
	static FDANpcTradeStats Visit(const FDAItemCatalog& Catalog, const UDANpcArchetype& Archetype, FDANpcRecord& Npc, FDARegionalMarket& Market);

	/** The price an NPC would list Good at against these top-of-book prices (0 = no ask/bid). Never below the good's floor. */
	static int64 ChooseSellPrice(int64 BestBid, int64 BestAsk, int64 BasePrice, int32 MinSellPercent);

	/** The price an NPC would bid for Good, or 0 when the book is too dear to buy now. Never above the good's ceiling. */
	static int64 ChooseBuyPrice(int64 BestBid, int64 BestAsk, int64 BasePrice, int32 MaxBuyPercent);
};
