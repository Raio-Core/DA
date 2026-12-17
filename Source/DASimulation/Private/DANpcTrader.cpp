// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcTrader.h"
#include "DANpcArchetype.h"
#include "Economy/DACoinPurse.h"
#include "Market/DAMarketAccount.h"
#include "Market/DARegionalMarket.h"

namespace
{
	/** Value x Percent / 100, rounded down. Prices are capped far below int64 overflow, and percents at 1000. */
	int64 PercentOf(int64 Value, int32 Percent)
	{
		return FMath::Max<int64>(0, Value) * FMath::Clamp(Percent, 0, 1000) / 100;
	}
}

FDAMarketItemSummary FDARegionalMarketPort::GetItemSummary(FName ItemId) const { return Market.GetItemSummary(ItemId, 1); }
TArray<FDAMarketOrder> FDARegionalMarketPort::GetOrdersOf(const FDATraderId& Trader) const { return Market.GetOrdersOf(Trader); }
EDAMarketResult FDARegionalMarketPort::CancelOrder(const FDATraderId& Trader, int64 OrderId) { return Market.CancelOrder(Trader, OrderId); }
FDAMarketCollectResult FDARegionalMarketPort::Collect(FDAMarketAccount& Account) { return Market.Collect(Account); }
FDAMarketPlaceResult FDARegionalMarketPort::PlaceOrder(FDAMarketAccount& Account, const FDAMarketOrderRequest& Request) { return Market.PlaceOrder(Catalog, Account, Request); }
int64 FDARegionalMarketPort::GetMaxUnitPrice() const { return Market.GetMaxUnitPrice(); }
int32 FDARegionalMarketPort::GetMaxOrderQuantity() const { return Market.GetMaxOrderQuantity(); }

FDATraderId FDANpcTrader::MakeTraderId(FDANpcId Id)
{
	return FDATraderId::Npc(FName(*FString::Printf(TEXT("Npc_%lld"), Id.Value)));
}

int64 FDANpcTrader::ChooseSellPrice(int64 BestBid, int64 BestAsk, int64 BasePrice, int32 MinSellPercent)
{
	const int64 Floor = FMath::Max<int64>(1, PercentOf(BasePrice, MinSellPercent));
	// A bid at or above the floor is a sale right now.
	if (BestBid >= Floor)
	{
		return BestBid;
	}
	// Otherwise rest one coin under the cheapest ask, or at the base price on an empty book, never under the floor.
	const int64 Target = BestAsk > 0 ? BestAsk - 1 : BasePrice;
	return FMath::Max(Floor, Target);
}

int64 FDANpcTrader::ChooseBuyPrice(int64 BestBid, int64 BestAsk, int64 BasePrice, int32 MaxBuyPercent)
{
	const int64 Ceiling = FMath::Max<int64>(1, PercentOf(BasePrice, MaxBuyPercent));
	// An ask inside the ceiling is a purchase right now.
	if (BestAsk > 0 && BestAsk <= Ceiling)
	{
		return BestAsk;
	}
	// The ask is too dear. Rest a bid one coin over the best bid (or at the base price), if that is inside the ceiling.
	if (BestAsk > 0)
	{
		const int64 Resting = BestBid > 0 ? BestBid + 1 : BasePrice;
		return FMath::Min(Resting, Ceiling);
	}
	return FMath::Min(BestBid > 0 ? BestBid + 1 : BasePrice, Ceiling);
}

FDANpcTradeStats FDANpcTrader::Visit(const FDAItemCatalog& Catalog, const UDANpcArchetype& Archetype, FDANpcRecord& Npc, IDANpcMarketPort& Market)
{
	FDANpcTradeStats Stats;
	const FDANpcTradePolicy& Policy = Archetype.TradePolicy;
	if (!Policy.bTrades || !Npc.IsAlive())
	{
		return Stats;
	}

	const FDATraderId Trader = MakeTraderId(Npc.Id);
	// The account works on a copy of the coin and writes it back at the end, so every step sees the same purse.
	FDACoinPurse Purse(Npc.Coins);
	FDAInventoryMarketAccount Account(Trader, Npc.Inventory, Purse, Catalog);

	auto Collect = [&]()
	{
		const int64 CoinBefore = Purse.GetCoins();
		const FDAMarketCollectResult Collected = Market.Collect(Account);
		if (Collected.Result == EDAMarketResult::Success)
		{
			Stats.CoinsEarned += FMath::Max<int64>(0, Purse.GetCoins() - CoinBefore);
		}
	};
	Collect();

	const int64 MaxPrice = Market.GetMaxUnitPrice();
	const int32 MaxQuantity = FMath::Min(Policy.MaxUnitsPerOrder, Market.GetMaxOrderQuantity());

	for (const FDANpcTradeGood& Good : Policy.Goods)
	{
		const FName ItemId = Good.GetItemId();
		if (ItemId.IsNone() || Good.BasePrice < 1 || Good.BuyUpTo < 0 || (Good.BuyUpTo > 0 && Good.BuyUpTo <= Good.KeepStock))
		{
			continue; // A bad policy entry is skipped, never guessed at.
		}

		const FDAMarketItemSummary Summary = Market.GetItemSummary(ItemId);
		const int64 BestBid = Summary.Bids.IsEmpty() ? 0 : Summary.Bids[0].UnitPrice;
		const int64 BestAsk = Summary.Asks.IsEmpty() ? 0 : Summary.Asks[0].UnitPrice;

		// What is resting for this item already (our own orders only).
		int32 RestingSell = 0;
		int32 RestingBuy = 0;
		TArray<FDAMarketOrder> Mine;
		for (const FDAMarketOrder& Order : Market.GetOrdersOf(Trader))
		{
			if (Order.ItemId == ItemId)
			{
				Mine.Add(Order);
				(Order.Side == EDAMarketSide::Sell ? RestingSell : RestingBuy) += Order.Remaining;
			}
		}

		// Goods in a resting sell order have left the bag but are still the NPC's, so they count toward its stock.
		const int32 Held = Account.CountItem(ItemId);
		const int32 SellAbove = FMath::Max(Good.KeepStock, Good.BuyUpTo);
		const int32 Surplus = FMath::Max(0, Held + RestingSell - SellAbove);
		const bool bWantSell = Surplus > 0;
		const bool bWantBuy = !bWantSell && Good.BuyUpTo > 0 && Held + RestingBuy < Good.BuyUpTo;

		const int64 SellPrice = bWantSell ? FMath::Clamp<int64>(ChooseSellPrice(BestBid, BestAsk, Good.BasePrice, Good.MinSellPercent), 1, MaxPrice) : 0;
		const int64 BuyPrice = bWantBuy ? FMath::Clamp<int64>(ChooseBuyPrice(BestBid, BestAsk, Good.BasePrice, Good.MaxBuyPercent), 1, MaxPrice) : 0;

		// An order of ours that already sits at the best price fits too: never undercut or outbid ourselves.
		const int64 SellFloor = FMath::Max<int64>(1, PercentOf(Good.BasePrice, Good.MinSellPercent));
		const int64 BuyCeiling = FMath::Max<int64>(1, PercentOf(Good.BasePrice, Good.MaxBuyPercent));

		// Cancel orders that no longer fit the decision. A refund lands in claims; the next Collect banks it.
		bool bCancelled = false;
		for (const FDAMarketOrder& Order : Mine)
		{
			const bool bFits =
				(Order.Side == EDAMarketSide::Sell && bWantSell && (Order.UnitPrice == SellPrice || (Order.UnitPrice == BestAsk && Order.UnitPrice >= SellFloor)))
				|| (Order.Side == EDAMarketSide::Buy && bWantBuy && (Order.UnitPrice == BuyPrice || (Order.UnitPrice == BestBid && Order.UnitPrice <= BuyCeiling)));
			if (!bFits && Market.CancelOrder(Trader, Order.OrderId) == EDAMarketResult::Success)
			{
				++Stats.OrdersCancelled;
				bCancelled = true;
				(Order.Side == EDAMarketSide::Sell ? RestingSell : RestingBuy) -= Order.Remaining;
			}
		}
		if (bCancelled)
		{
			Collect();
		}

		auto Place = [&](EDAMarketSide Side, int64 Price, int32 Quantity)
		{
			FDAMarketOrderRequest Request;
			Request.ItemId = ItemId;
			Request.Side = Side;
			Request.UnitPrice = Price;
			Request.Quantity = FMath::Clamp(Quantity, 0, MaxQuantity);
			if (Request.Quantity <= 0)
			{
				return;
			}
			const int64 CoinBefore = Purse.GetCoins();
			const FDAMarketPlaceResult Result = Market.PlaceOrder(Account, Request);
			if (!Result.Succeeded())
			{
				return; // Refused (fee, room, limits): nothing changed, try again next visit.
			}
			++Stats.OrdersPlaced;
			if (Side == EDAMarketSide::Sell)
			{
				Stats.UnitsSold += Result.FilledQuantity;
				Stats.CoinsEarned += FMath::Max<int64>(0, Purse.GetCoins() - CoinBefore);
			}
			else
			{
				Stats.UnitsBought += Result.FilledQuantity;
				Stats.CoinsSpent += FMath::Max<int64>(0, CoinBefore - Purse.GetCoins());
			}
		};

		if (bWantSell)
		{
			Place(EDAMarketSide::Sell, SellPrice, Surplus - RestingSell);
		}
		else if (bWantBuy)
		{
			// Only spend coin above the reserve, and never order more than that buys at the chosen price.
			const int64 Budget = FMath::Max<int64>(0, Purse.GetCoins() - Policy.CoinReserve);
			const int32 Needed = Good.BuyUpTo - Held - RestingBuy;
			// A resting buy order is only topped up if it was cancelled; otherwise Needed already counts it.
			const int32 Affordable = static_cast<int32>(FMath::Min<int64>(Budget / FMath::Max<int64>(1, BuyPrice), MAX_int32));
			Place(EDAMarketSide::Buy, BuyPrice, FMath::Min(Needed, Affordable));
		}
	}

	Collect();
	Npc.Coins = Purse.GetCoins();
	return Stats;
}
