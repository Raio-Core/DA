// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcTrader.h"
#include "DANpcArchetype.h"
#include "Economy/DACoinPurse.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"
#include "Market/DAMarketAccount.h"
#include "Market/DARegionalMarket.h"

namespace
{
	/** Value x Percent / 100, rounded down. Prices are capped far below int64 overflow, and percents at 1000. */
	int64 PercentOf(int64 Value, int32 Percent)
	{
		return FMath::Max<int64>(0, Value) * FMath::Clamp(Percent, 0, 1000) / 100;
	}

	/** Units of a need's food that cover Amount of that need, rounded up. */
	int32 UnitsToCover(double Amount, float Restore)
	{
		if (Amount <= 0.0 || Restore <= 0.f)
		{
			return 0;
		}
		return static_cast<int32>(FMath::Min(1000.0, FMath::CeilToDouble(Amount / Restore - 1e-6)));
	}

	/** Takes Amount off a counter, never below zero. */
	void Release(TMap<FName, int32>& Counter, FName ItemId, int32 Amount)
	{
		if (int32* Used = Counter.Find(ItemId))
		{
			*Used = FMath::Max(0, *Used - Amount);
		}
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

int64 FDANpcTrader::AnchorPrice(const FDANpcTradePolicy& Policy, FName ItemId, int64 RememberedPrice)
{
	const int64 Base = Policy.GetBasePrice(ItemId);
	if (RememberedPrice <= 0)
	{
		return Base;
	}
	const int64 Low = FMath::Max<int64>(1, PercentOf(Base, Policy.HistoryMinPercent));
	const int64 High = FMath::Max(Low, PercentOf(Base, Policy.HistoryMaxPercent));
	return FMath::Clamp(RememberedPrice, Low, High);
}

TArray<FDANpcTradeGood> FDANpcTrader::BuildNeedGoods(const FDAItemCatalog& Catalog, const UDANpcArchetype& Archetype, const FDANpcRecord& Npc,
	const IDANpcMarketPort& Market, FDANpcRegionTradeState* Region)
{
	TArray<FDANpcTradeGood> Out;
	const FDANpcTradePolicy& Policy = Archetype.TradePolicy;
	if (!Policy.bTradeForNeeds)
	{
		return Out;
	}

	TMap<FName, int64> Anchors;
	auto Anchor = [&](FName ItemId) -> int64
	{
		if (const int64* Known = Anchors.Find(ItemId))
		{
			return *Known;
		}
		const FDAMarketItemSummary Summary = Market.GetItemSummary(ItemId);
		const int64 Remembered = Region ? Region->ObservePrice(ItemId, Summary) : Summary.LastTradePrice;
		const int64 Price = AnchorPrice(Policy, ItemId, Remembered);
		Anchors.Add(ItemId, Price);
		return Price;
	};

	struct FWant
	{
		int32 Keep = 0;
		int32 Buy = 0;
		int32 MaxBuyPercent = 0; // 0 = the good's default
	};
	TMap<FName, FWant> Wants;
	TArray<FName> Order;
	auto Touch = [&](FName ItemId) -> FWant&
	{
		if (!Wants.Contains(ItemId))
		{
			Order.Add(ItemId);
		}
		return Wants.FindOrAdd(ItemId);
	};

	// What the NPC makes, and the recipe it makes each output with (its first, by preference).
	TArray<const UDARecipeDefinition*> Recipes;
	TMap<FName, const UDARecipeDefinition*> MadeBy;
	for (const FPrimaryAssetId& RecipeAsset : Archetype.WorkRecipes)
	{
		if (const UDARecipeDefinition* Recipe = Catalog.FindRecipeDefinition(RecipeAsset.PrimaryAssetName))
		{
			Recipes.Add(Recipe);
			for (const FDAItemAmount& Output : Recipe->Outputs)
			{
				if (Output.Count > 0 && !MadeBy.Contains(Output.GetItemId()))
				{
					MadeBy.Add(Output.GetItemId(), Recipe);
				}
			}
		}
	}

	// Demand from needs: a stock of the preferred food for each need, less what other food it holds already covers.
	// "Preferred" is the cheapest meal on offer here (best ask per unit of need it restores), so a village eats the
	// turnips and eggs its fields give instead of all bidding for dear roast meat. With nothing on offer it is the first.
	for (const EDANeed Need : { EDANeed::Hunger, EDANeed::Rest, EDANeed::Safety })
	{
		const FDANpcConsumable* Preferred = nullptr;
		const FDANpcConsumable* PreferredOnOffer = nullptr;
		double CheapestPerRestore = 0.0;
		double HeldCover = 0.0;
		for (const FDANpcConsumable& Food : Archetype.Consumables)
		{
			if (Food.Need != Need || Food.Restore <= 0.f || !Catalog.FindItemDefinition(Food.GetItemId()))
			{
				continue;
			}
			if (!Preferred)
			{
				Preferred = &Food;
			}
			const FDAMarketItemSummary Offer = Market.GetItemSummary(Food.GetItemId());
			if (!Offer.Asks.IsEmpty() && Offer.Asks[0].UnitPrice > 0)
			{
				const double PerRestore = static_cast<double>(Offer.Asks[0].UnitPrice) / Food.Restore;
				if (!PreferredOnOffer || PerRestore < CheapestPerRestore)
				{
					PreferredOnOffer = &Food;
					CheapestPerRestore = PerRestore;
				}
			}
			HeldCover += static_cast<double>(Npc.Inventory.CountItem(Food.GetItemId())) * Food.Restore;
		}
		if (PreferredOnOffer)
		{
			Preferred = PreferredOnOffer;
		}
		if (!Preferred)
		{
			continue;
		}
		const FDANeedRule& Rule = Archetype.GetNeedRule(Need);
		const double StockAmount = static_cast<double>(Rule.DecayPerSimHour) * FMath::Max(0.f, Policy.FoodStockSimHours);
		// Other food it holds is kept, never sold, up to what a full stock of it would be.
		for (const FDANpcConsumable& Food : Archetype.Consumables)
		{
			if (Food.Need == Need && &Food != Preferred && Food.Restore > 0.f && Catalog.FindItemDefinition(Food.GetItemId()))
			{
				FWant& Other = Touch(Food.GetItemId());
				Other.Keep = FMath::Max(Other.Keep, UnitsToCover(StockAmount, Food.Restore));
			}
		}
		const FName FoodId = Preferred->GetItemId();
		const double OtherCover = HeldCover - static_cast<double>(Npc.Inventory.CountItem(FoodId)) * Preferred->Restore;
		const int32 Units = UnitsToCover(StockAmount - OtherCover, Preferred->Restore);
		const bool bHungryWithNothing = HeldCover <= 0.0 && Npc.Needs.Get(Need) < Rule.ActBelow;
		FWant& Want = Touch(FoodId);
		if (MadeBy.Contains(FoodId) && !bHungryWithNothing)
		{
			// It bakes its own bread: keep a stock, buy flour instead.
			Want.Keep = FMath::Max(Want.Keep, UnitsToCover(StockAmount, Preferred->Restore));
		}
		else
		{
			Want.Buy = FMath::Max(Want.Buy, FMath::Max(Units, bHungryWithNothing ? 1 : 0));
		}
		if (bHungryWithNothing)
		{
			Want.MaxBuyPercent = FMath::Max(Want.MaxBuyPercent, Policy.HungryBuyPercent);
		}
	}

	// Demand from work: inputs for CraftsToStock crafts of each recipe. What it makes itself is kept, not bought.
	for (const UDARecipeDefinition* Recipe : Recipes)
	{
		for (const FDAItemAmount& Input : Recipe->Inputs)
		{
			if (Input.Count <= 0 || Input.GetItemId().IsNone())
			{
				continue;
			}
			const int32 Needed = static_cast<int32>(FMath::Min<int64>(static_cast<int64>(Input.Count) * FMath::Max(0, Policy.CraftsToStock), 100000));
			FWant& Want = Touch(Input.GetItemId());
			(MadeBy.Contains(Input.GetItemId()) ? Want.Keep : Want.Buy) += Needed;
		}
	}

	// Its kit stays with it.
	for (const FDAItemAmount& Kit : Archetype.StartingItems)
	{
		if (Kit.Count > 0 && !Kit.GetItemId().IsNone())
		{
			FWant& Want = Touch(Kit.GetItemId());
			Want.Keep = FMath::Max(Want.Keep, Kit.Count);
		}
	}

	// Supply: everything else it holds or still has listed. Harvests, loot and craft surplus all land here.
	auto TouchOther = [&](FName ItemId)
	{
		if (!ItemId.IsNone() && !Wants.Contains(ItemId))
		{
			Touch(ItemId).Keep = FMath::Max(0, Policy.KeepOtherItems);
		}
	};
	for (const FDAInventorySlot& Slot : Npc.Inventory.Slots)
	{
		if (!Slot.IsEmpty())
		{
			TouchOther(Slot.ItemId);
		}
	}
	const TArray<FDAMarketOrder> OwnOrders = Market.GetOrdersOf(MakeTraderId(Npc.Id));
	for (const FDAMarketOrder& Resting : OwnOrders)
	{
		TouchOther(Resting.ItemId);
	}
	TSet<FName> EatenFor;
	for (const FDANpcConsumable& Food : Archetype.Consumables)
	{
		EatenFor.Add(Food.GetItemId());
	}

	Order.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });
	for (const FName& ItemId : Order)
	{
		bool bFixed = false;
		for (const FDANpcTradeGood& Fixed : Policy.Goods)
		{
			bFixed |= Fixed.GetItemId() == ItemId;
		}
		if (bFixed || !Catalog.FindItemDefinition(ItemId))
		{
			continue;
		}
		const FWant& Want = Wants.FindChecked(ItemId);
		FDANpcTradeGood Good;
		Good.Item = FPrimaryAssetId(UDAItemDefinition::ItemAssetType, ItemId);
		Good.BasePrice = Anchor(ItemId);
		if (Want.Buy > 0)
		{
			// Visit holds max(KeepStock, BuyUpTo) and needs BuyUpTo above KeepStock, so a kept item it also buys is a buy target.
			Good.BuyUpTo = FMath::Max(Want.Buy, Want.Keep);
			Good.KeepStock = 0;
		}
		else
		{
			Good.KeepStock = Want.Keep;
			// Food it eats is listed only up to MaxFoodListed units; the rest stays in its pack, where hungry neighbours
			// can be given it (FDANpcSharing). Otherwise a village's harvest sits unsold in escrow, priced above what
			// anyone with coin left will pay, while the village starves.
			if (Policy.MaxFoodListed > 0 && EatenFor.Contains(ItemId))
			{
				int64 Listed = 0;
				for (const FDAMarketOrder& Resting : OwnOrders)
				{
					Listed += (Resting.ItemId == ItemId && Resting.Side == EDAMarketSide::Sell) ? Resting.Remaining : 0;
				}
				const int64 Held = Npc.Inventory.CountItem(ItemId) + Listed;
				Good.KeepStock = static_cast<int32>(FMath::Clamp<int64>(FMath::Max<int64>(Good.KeepStock, Held - Policy.MaxFoodListed), 0, MAX_int32));
			}
		}
		if (Want.MaxBuyPercent > 0)
		{
			Good.MaxBuyPercent = FMath::Clamp(FMath::Max(Good.MaxBuyPercent, Want.MaxBuyPercent), 1, 1000);
		}
		// Never sell what it crafts under what the inputs cost today, with its margin.
		if (const UDARecipeDefinition* const* Recipe = MadeBy.Find(ItemId))
		{
			int64 InputCost = 0;
			for (const FDAItemAmount& Input : (*Recipe)->Inputs)
			{
				if (Input.Count > 0 && !Input.GetItemId().IsNone())
				{
					InputCost += static_cast<int64>(Input.Count) * Anchor(Input.GetItemId());
				}
			}
			int32 Made = 0;
			for (const FDAItemAmount& Output : (*Recipe)->Outputs)
			{
				Made += Output.GetItemId() == ItemId ? FMath::Max(0, Output.Count) : 0;
			}
			if (InputCost > 0 && Made > 0)
			{
				const int64 CostFloor = (PercentOf(InputCost, Policy.CraftProfitPercent) + Made - 1) / Made;
				const int64 Percent = (CostFloor * 100 + Good.BasePrice - 1) / Good.BasePrice;
				Good.MinSellPercent = static_cast<int32>(FMath::Clamp<int64>(FMath::Max<int64>(Good.MinSellPercent, Percent), 1, 1000));
			}
		}
		Out.Add(Good);
	}
	return Out;
}

FDANpcTradeStats FDANpcTrader::Visit(const FDAItemCatalog& Catalog, const UDANpcArchetype& Archetype, FDANpcRecord& Npc, IDANpcMarketPort& Market)
{
	return Visit(Catalog, Archetype, Npc, Market, FDANpcVisitOptions());
}

FDANpcTradeStats FDANpcTrader::Visit(const FDAItemCatalog& Catalog, const UDANpcArchetype& Archetype, FDANpcRecord& Npc, IDANpcMarketPort& Market, const FDANpcVisitOptions& Options)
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

	FDANpcRegionTradeState* Region = Options.Region;
	const FDANpcMarketLimits NoLimits;
	const FDANpcMarketLimits& Limits = Options.Limits ? *Options.Limits : NoLimits;
	if (Region)
	{
		Region->BeginVisit(Options.SimTimeSeconds);
	}
	// Coin this visit has put into buy orders, for MaxCoinsPerVisit.
	int64 VisitCommitted = 0;

	TArray<FDANpcTradeGood> Goods = Policy.Goods;
	Goods.Append(BuildNeedGoods(Catalog, Archetype, Npc, Market, Region));

	for (const FDANpcTradeGood& Good : Goods)
	{
		const FName ItemId = Good.GetItemId();
		if (ItemId.IsNone() || Good.BasePrice < 1 || Good.BuyUpTo < 0 || (Good.BuyUpTo > 0 && Good.BuyUpTo <= Good.KeepStock))
		{
			continue; // A bad policy entry is skipped, never guessed at.
		}

		const FDAMarketItemSummary Summary = Market.GetItemSummary(ItemId);
		if (Region)
		{
			Region->ObservePrice(ItemId, Summary);
		}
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
		// Short of stock means a buy order belongs on the book, even when one already resting covers the gap
		// (counting it here would cancel a good order every other visit).
		const bool bWantBuy = !bWantSell && Good.BuyUpTo > 0 && Held < Good.BuyUpTo;

		const int64 SellPrice = bWantSell ? FMath::Clamp<int64>(ChooseSellPrice(BestBid, BestAsk, Good.BasePrice, Good.MinSellPercent), 1, MaxPrice) : 0;
		const int64 BuyPrice = bWantBuy ? FMath::Clamp<int64>(ChooseBuyPrice(BestBid, BestAsk, Good.BasePrice, Good.MaxBuyPercent), 1, MaxPrice) : 0;

		// An order of ours that already sits at the best price fits too: never undercut or outbid ourselves.
		const int64 SellFloor = FMath::Max<int64>(1, PercentOf(Good.BasePrice, Good.MinSellPercent));
		const int64 BuyCeiling = FMath::Max<int64>(1, PercentOf(Good.BasePrice, Good.MaxBuyPercent));

		// Resting at the best price only fits while there is no trade to take right now: a bid inside the floor, or an
		// ask inside the ceiling (say a hungry NPC's ceiling just rose), must be taken rather than waited on.
		const bool bSellNow = bWantSell && BestBid >= SellFloor;
		const bool bBuyNow = bWantBuy && BestAsk > 0 && BuyPrice == BestAsk;

		// Cancel orders that no longer fit the decision. A refund lands in claims; the next Collect banks it.
		bool bCancelled = false;
		for (const FDAMarketOrder& Order : Mine)
		{
			const bool bFits =
				(Order.Side == EDAMarketSide::Sell && bWantSell && (Order.UnitPrice == SellPrice || (!bSellNow && Order.UnitPrice == BestAsk && Order.UnitPrice >= SellFloor)))
				|| (Order.Side == EDAMarketSide::Buy && bWantBuy && (Order.UnitPrice == BuyPrice || (!bBuyNow && Order.UnitPrice == BestBid && Order.UnitPrice <= BuyCeiling)));
			if (!bFits && Market.CancelOrder(Trader, Order.OrderId) == EDAMarketResult::Success)
			{
				++Stats.OrdersCancelled;
				bCancelled = true;
				// What a cancelled order had committed goes back to the region's allowance for today.
				if (Region)
				{
					if (Order.Side == EDAMarketSide::Sell)
					{
						Release(Region->UnitsListed, ItemId, Order.Remaining);
					}
					else
					{
						Release(Region->UnitsBid, ItemId, Order.Remaining);
						Region->CoinsCommitted = FMath::Max<int64>(0, Region->CoinsCommitted - Order.GetEscrowedCoins());
					}
				}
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
			int32 Allowed = MaxQuantity;
			if (Region)
			{
				// The region's caps for all NPCs today (FDANpcMarketLimits).
				const bool bSell = Side == EDAMarketSide::Sell;
				const int32 Used = (bSell ? Region->UnitsListed : Region->UnitsBid).FindOrAdd(ItemId);
				const int64 Left = FDANpcRegionTradeState::Remaining(bSell ? Limits.MaxUnitsListedPerItemPerDay : Limits.MaxUnitsBidPerItemPerDay, Used);
				Allowed = static_cast<int32>(FMath::Min<int64>(Allowed, Left));
			}
			Request.Quantity = FMath::Clamp(Quantity, 0, Allowed);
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
			if (Side == EDAMarketSide::Buy)
			{
				VisitCommitted += Price * Request.Quantity;
			}
			if (Region)
			{
				if (Side == EDAMarketSide::Sell)
				{
					Region->UnitsListed.FindOrAdd(ItemId) += Request.Quantity;
				}
				else
				{
					Region->UnitsBid.FindOrAdd(ItemId) += Request.Quantity;
					Region->CoinsCommitted += Price * Request.Quantity;
				}
			}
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
			int64 Budget = FMath::Max<int64>(0, Purse.GetCoins() - Policy.CoinReserve);
			Budget = FMath::Min(Budget, FDANpcRegionTradeState::Remaining(Policy.MaxCoinsPerVisit, VisitCommitted));
			if (Region)
			{
				Budget = FMath::Min(Budget, FDANpcRegionTradeState::Remaining(Limits.MaxCoinsPerRegionPerDay, Region->CoinsCommitted));
			}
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
