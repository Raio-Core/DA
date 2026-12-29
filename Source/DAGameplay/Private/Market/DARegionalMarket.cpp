// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Market/DARegionalMarket.h"
#include "Market/DAMarketAccount.h"

namespace DARegionalMarketPrivate
{
	/** True if A comes before B on the bid side: higher price, then earlier. */
	bool BidBefore(const FDAMarketOrder& A, const FDAMarketOrder& B)
	{
		return A.UnitPrice > B.UnitPrice || (A.UnitPrice == B.UnitPrice && A.Sequence < B.Sequence);
	}

	/** True if A comes before B on the ask side: lower price, then earlier. */
	bool AskBefore(const FDAMarketOrder& A, const FDAMarketOrder& B)
	{
		return A.UnitPrice < B.UnitPrice || (A.UnitPrice == B.UnitPrice && A.Sequence < B.Sequence);
	}

	/** True if a resting order at RestingPrice can trade with an incoming order on IncomingSide at IncomingLimit. */
	bool Crosses(EDAMarketSide IncomingSide, int64 IncomingLimit, int64 RestingPrice)
	{
		return IncomingSide == EDAMarketSide::Buy ? RestingPrice <= IncomingLimit : RestingPrice >= IncomingLimit;
	}

	/** Takes out of Marks those that go with Count of the Held items they belong to. Plain items go first. */
	TArray<FDAItemProvenance> TakeMarks(TArray<FDAItemProvenance>& Marks, int32 Held, int32 Count)
	{
		const int32 NumPlain = FMath::Max(0, Held - Marks.Num());
		const int32 NumTaken = FMath::Clamp(Count - NumPlain, 0, Marks.Num());
		TArray<FDAItemProvenance> Taken(Marks.GetData(), NumTaken);
		Marks.RemoveAt(0, NumTaken);
		return Taken;
	}
}

void FDARegionalMarket::Initialize(FName InRegionId, const FDAMarketTuning& InTuning)
{
	RegionId = InRegionId;
	Tuning = InTuning;
	Orders.Reset();
	Books.Reset();
	Claims.Reset();
	OrdersByTrader.Reset();
	NextOrderId = 1;
	NextSequence = 1;
	ListingFeesCollected = 0;
	SalesTaxCollected = 0;
}

// ---- Fees and limits ----

int64 FDARegionalMarket::BasisPointsOf(int64 Value, int32 BasisPoints)
{
	if (Value <= 0 || BasisPoints <= 0)
	{
		return 0;
	}
	const int64 Bp = FMath::Min(BasisPoints, 10000);
	// Split so Value x Bp never overflows: (Value / 10000) x Bp + (Value % 10000) x Bp / 10000.
	return (Value / 10000) * Bp + ((Value % 10000) * Bp) / 10000;
}

int64 FDARegionalMarket::ComputeListingFee(int64 RestingValue) const
{
	if (RestingValue <= 0)
	{
		return 0;
	}
	const int64 Fee = BasisPointsOf(RestingValue, Tuning.ListingFeeBasisPoints);
	return FMath::Max(Fee, FMath::Clamp<int64>(Tuning.MinListingFee, 0, HardMaxUnitPrice));
}

int64 FDARegionalMarket::ComputeSalesTax(int64 SaleValue) const
{
	return BasisPointsOf(SaleValue, Tuning.SalesTaxBasisPoints);
}

int64 FDARegionalMarket::GetMaxUnitPrice() const
{
	return FMath::Clamp<int64>(Tuning.MaxUnitPrice, 1, HardMaxUnitPrice);
}

int32 FDARegionalMarket::GetMaxOrderQuantity() const
{
	return FMath::Clamp(Tuning.MaxOrderQuantity, 1, HardMaxQuantity);
}

// ---- Placing ----

EDAMarketResult FDARegionalMarket::ValidateRequest(const FDAItemCatalog& Catalog, const FDATraderId& Trader, const FDAMarketOrderRequest& Request) const
{
	if (!Trader.IsValid())
	{
		return EDAMarketResult::InvalidTrader;
	}
	if (Request.Side != EDAMarketSide::Buy && Request.Side != EDAMarketSide::Sell)
	{
		return EDAMarketResult::InvalidQuantity;
	}
	if (Request.ItemId.IsNone() || !Catalog.FindItemDefinition(Request.ItemId))
	{
		return EDAMarketResult::UnknownItem;
	}
	if (Request.UnitPrice <= 0 || Request.UnitPrice > GetMaxUnitPrice())
	{
		return EDAMarketResult::InvalidPrice;
	}
	if (Request.Quantity <= 0 || Request.Quantity > GetMaxOrderQuantity())
	{
		return EDAMarketResult::InvalidQuantity;
	}
	return EDAMarketResult::Success;
}

EDAMarketResult FDARegionalMarket::PlanMatches(const FDATraderId& Trader, const FDAMarketOrderRequest& Request, TArray<FPlannedFill>& OutPlan, int32& OutFilled) const
{
	using namespace DARegionalMarketPrivate;

	OutPlan.Reset();
	OutFilled = 0;

	const FDAMarketItemBook* Book = Books.Find(Request.ItemId);
	if (!Book)
	{
		return EDAMarketResult::Success;
	}

	const TArray<int64>& Opposite = Request.Side == EDAMarketSide::Buy ? Book->Asks : Book->Bids;
	int32 Remaining = Request.Quantity;
	for (const int64 RestingId : Opposite)
	{
		if (Remaining <= 0)
		{
			break;
		}
		const FDAMarketOrder* Resting = Orders.Find(RestingId);
		if (!Resting)
		{
			continue; // Index out of step; CheckInvariants reports it.
		}
		if (!Crosses(Request.Side, Request.UnitPrice, Resting->UnitPrice))
		{
			break; // Sorted best first: nothing further crosses.
		}
		if (Resting->Owner == Trader)
		{
			return EDAMarketResult::SelfTrade;
		}
		FPlannedFill& Fill = OutPlan.AddDefaulted_GetRef();
		Fill.RestingOrderId = RestingId;
		Fill.Quantity = FMath::Min(Remaining, Resting->Remaining);
		Fill.UnitPrice = Resting->UnitPrice;
		Remaining -= Fill.Quantity;
		OutFilled += Fill.Quantity;
	}
	return EDAMarketResult::Success;
}

EDAMarketResult FDARegionalMarket::TakeEscrow(FDAMarketAccount& Account, const FDAMarketOrderRequest& Request, int64 Fee, TArray<FDAItemProvenance>& OutMarks)
{
	const int64 CoinNeeded = (Request.Side == EDAMarketSide::Buy ? Request.UnitPrice * Request.Quantity : 0) + Fee;

	// Check everything first.
	if (Account.GetCoins() < CoinNeeded)
	{
		return EDAMarketResult::NotEnoughCoins;
	}
	if (Request.Side == EDAMarketSide::Sell && Account.CountItem(Request.ItemId) < Request.Quantity)
	{
		return EDAMarketResult::NotEnoughItems;
	}

	// Then take coin, then items, undoing the coin if the items fail.
	if (CoinNeeded > 0 && !Account.RemoveCoins(CoinNeeded))
	{
		return EDAMarketResult::NotEnoughCoins;
	}
	if (Request.Side == EDAMarketSide::Sell)
	{
		const EDAInventoryResult ItemResult = Account.RemoveItem(Request.ItemId, Request.Quantity, OutMarks);
		if (ItemResult != EDAInventoryResult::Success)
		{
			if (CoinNeeded > 0)
			{
				// We just took this much, so the purse has room for it.
				const bool bRefunded = Account.AddCoins(CoinNeeded);
				ensure(bRefunded);
			}
			return EDAMarketResult::NotEnoughItems;
		}
	}
	return EDAMarketResult::Success;
}

FDAMarketPlaceResult FDARegionalMarket::PlaceOrder(const FDAItemCatalog& Catalog, FDAMarketAccount& Account, const FDAMarketOrderRequest& Request, TArray<FDAMarketFill>* OutFills)
{
	FDAMarketPlaceResult Out;
	const FDATraderId Trader = Account.GetTraderId();

	Out.Result = ValidateRequest(Catalog, Trader, Request);
	if (Out.Result != EDAMarketResult::Success)
	{
		return Out;
	}

	// 1. Plan the trades without changing anything.
	TArray<FPlannedFill> Plan;
	int32 Filled = 0;
	Out.Result = PlanMatches(Trader, Request, Plan, Filled);
	if (Out.Result != EDAMarketResult::Success)
	{
		return Out;
	}

	const int32 Resting = Request.Quantity - Filled;
	if (Resting > 0 && NumOrdersOf(Trader) >= Tuning.MaxOrdersPerTrader)
	{
		Out.Result = EDAMarketResult::TooManyOrders;
		return Out;
	}
	const int64 Fee = ComputeListingFee(Request.UnitPrice * Resting);

	// 2. Take escrow and fee. The only step that touches the account, and it is all or nothing.
	TArray<FDAItemProvenance> EscrowedMarks;
	int32 EscrowedItems = Request.Side == EDAMarketSide::Sell ? Request.Quantity : 0;
	Out.Result = TakeEscrow(Account, Request, Fee, EscrowedMarks);
	if (Out.Result != EDAMarketResult::Success)
	{
		return Out;
	}
	ListingFeesCollected += Fee;

	// 3. Settle each planned trade. Only market state and claims change from here, so nothing can fail.
	FDAMarketItemBook& Book = Books.FindOrAdd(Request.ItemId);
	for (const FPlannedFill& Planned : Plan)
	{
		FDAMarketOrder* RestingOrder = Orders.Find(Planned.RestingOrderId);
		check(RestingOrder);

		const bool bIncomingBuy = Request.Side == EDAMarketSide::Buy;
		const FDATraderId Buyer = bIncomingBuy ? Trader : RestingOrder->Owner;
		const FDATraderId Seller = bIncomingBuy ? RestingOrder->Owner : Trader;
		const int64 SaleValue = Planned.UnitPrice * Planned.Quantity;
		const int64 Tax = ComputeSalesTax(SaleValue);

		const TArray<FDAItemProvenance> SoldMarks = bIncomingBuy
			? DARegionalMarketPrivate::TakeMarks(RestingOrder->Marks, RestingOrder->Remaining, Planned.Quantity)
			: DARegionalMarketPrivate::TakeMarks(EscrowedMarks, EscrowedItems, Planned.Quantity);
		if (!bIncomingBuy)
		{
			EscrowedItems -= Planned.Quantity;
		}
		ClaimsFor(Buyer).AddItem(Request.ItemId, Planned.Quantity, SoldMarks);
		ClaimsFor(Seller).AddCoins(SaleValue - Tax);
		SalesTaxCollected += Tax;

		// An incoming buy escrowed its own limit; it paid the (lower or equal) resting price, so refund the difference.
		if (bIncomingBuy && Request.UnitPrice > Planned.UnitPrice)
		{
			ClaimsFor(Buyer).AddCoins((Request.UnitPrice - Planned.UnitPrice) * Planned.Quantity);
		}

		Book.LastTradePrice = Planned.UnitPrice;
		Book.TradedQuantity += Planned.Quantity;

		if (OutFills)
		{
			FDAMarketFill& Fill = OutFills->AddDefaulted_GetRef();
			Fill.ItemId = Request.ItemId;
			Fill.BuyOrderId = bIncomingBuy ? 0 : RestingOrder->OrderId;
			Fill.SellOrderId = bIncomingBuy ? RestingOrder->OrderId : 0;
			Fill.Buyer = Buyer;
			Fill.Seller = Seller;
			Fill.Quantity = Planned.Quantity;
			Fill.UnitPrice = Planned.UnitPrice;
			Fill.Tax = Tax;
			Fill.bBuyerWasIncoming = bIncomingBuy;
		}

		RestingOrder->Remaining -= Planned.Quantity;
		check(RestingOrder->Remaining >= 0);
		if (RestingOrder->Remaining == 0)
		{
			RemoveOrder(Planned.RestingOrderId);
		}
	}

	// 4. Rest whatever did not fill.
	if (Resting > 0)
	{
		FDAMarketOrder Order;
		Order.OrderId = NextOrderId++;
		Order.Owner = Trader;
		Order.ItemId = Request.ItemId;
		Order.Side = Request.Side;
		Order.UnitPrice = Request.UnitPrice;
		Order.Quantity = Resting;
		Order.Remaining = Resting;
		Order.Sequence = NextSequence++;
		Order.Marks = MoveTemp(EscrowedMarks);

		Orders.Add(Order.OrderId, Order);
		InsertIntoBook(Order);
		OrdersByTrader.FindOrAdd(Trader).Add(Order.OrderId);
		Out.OrderId = Order.OrderId;

		// The fill IDs of the incoming order are known now that it rests.
		if (OutFills)
		{
			for (int32 Index = OutFills->Num() - Plan.Num(); Index < OutFills->Num(); ++Index)
			{
				FDAMarketFill& Fill = (*OutFills)[Index];
				(Fill.bBuyerWasIncoming ? Fill.BuyOrderId : Fill.SellOrderId) = Order.OrderId;
			}
		}
	}

	Out.FilledQuantity = Filled;
	Out.RestingQuantity = Resting;
	Out.ListingFee = Fee;
	return Out;
}

// ---- Cancelling and collecting ----

EDAMarketResult FDARegionalMarket::CancelOrder(const FDATraderId& Trader, int64 OrderId)
{
	const FDAMarketOrder* Order = Orders.Find(OrderId);
	if (!Order)
	{
		return EDAMarketResult::UnknownOrder;
	}
	if (Order->Owner != Trader)
	{
		return EDAMarketResult::NotOrderOwner;
	}

	FDAMarketClaims& OwnerClaims = ClaimsFor(Trader);
	if (Order->Side == EDAMarketSide::Buy)
	{
		OwnerClaims.AddCoins(Order->GetEscrowedCoins());
	}
	else
	{
		OwnerClaims.AddItem(Order->ItemId, Order->Remaining, Order->Marks);
	}
	RemoveOrder(OrderId);
	return EDAMarketResult::Success;
}

FDAMarketCollectResult FDARegionalMarket::Collect(FDAMarketAccount& Account)
{
	FDAMarketCollectResult Out;
	const FDATraderId Trader = Account.GetTraderId();
	FDAMarketClaims* TraderClaims = Trader.IsValid() ? Claims.Find(Trader) : nullptr;
	if (!TraderClaims || TraderClaims->IsEmpty())
	{
		Out.Result = Trader.IsValid() ? EDAMarketResult::NothingToCollect : EDAMarketResult::InvalidTrader;
		return Out;
	}

	// Coin: as much as the purse can hold.
	const int64 CoinsToMove = FMath::Min(TraderClaims->Coins, FMath::Max<int64>(0, Account.GetCoinRoom()));
	if (CoinsToMove > 0 && Account.AddCoins(CoinsToMove))
	{
		TraderClaims->Coins -= CoinsToMove;
		Out.CoinsCollected = CoinsToMove;
	}

	// Items: marked copies one by one, then the largest count of plain ones that fits (fitting is monotonic, so binary search).
	for (FDAMarketClaimItem& Claim : TraderClaims->Items)
	{
		int64 Moved = 0;
		while (!Claim.Marks.IsEmpty() && Claim.Count > 0 && Account.AddMarkedItem(Claim.ItemId, Claim.Marks[0]) == EDAInventoryResult::Success)
		{
			Claim.Marks.RemoveAt(0);
			--Claim.Count;
			++Moved;
		}
		while (Claim.Count > Claim.Marks.Num())
		{
			const int32 Try = static_cast<int32>(FMath::Min<int64>(Claim.Count - Claim.Marks.Num(), HardMaxQuantity));
			int32 Fits = 0;
			if (Account.CanAddItem(Claim.ItemId, Try) == EDAInventoryResult::Success)
			{
				Fits = Try;
			}
			else
			{
				int32 Low = 0;       // known to fit (0 always does)
				int32 High = Try;    // known not to fit
				while (High - Low > 1)
				{
					const int32 Mid = Low + (High - Low) / 2;
					if (Account.CanAddItem(Claim.ItemId, Mid) == EDAInventoryResult::Success)
					{
						Low = Mid;
					}
					else
					{
						High = Mid;
					}
				}
				Fits = Low;
			}
			if (Fits <= 0 || Account.AddItem(Claim.ItemId, Fits) != EDAInventoryResult::Success)
			{
				break;
			}
			Claim.Count -= Fits;
			Moved += Fits;
			if (Fits < Try)
			{
				break; // Full now.
			}
		}
		if (Moved > 0)
		{
			Out.ItemsCollected.Emplace(Claim.ItemId, Moved);
		}
	}

	TraderClaims->Items.RemoveAll([](const FDAMarketClaimItem& Claim) { return Claim.Count <= 0; });
	Out.bSomethingLeft = !TraderClaims->IsEmpty();
	if (!Out.bSomethingLeft)
	{
		Claims.Remove(Trader);
	}

	const bool bMovedAnything = Out.CoinsCollected > 0 || Out.ItemsCollected.Num() > 0;
	Out.Result = bMovedAnything ? EDAMarketResult::Success : EDAMarketResult::NothingToCollect;
	return Out;
}

// ---- Book upkeep ----

void FDARegionalMarket::InsertIntoBook(const FDAMarketOrder& Order)
{
	using namespace DARegionalMarketPrivate;

	FDAMarketItemBook& Book = Books.FindOrAdd(Order.ItemId);
	TArray<int64>& Side = Order.Side == EDAMarketSide::Buy ? Book.Bids : Book.Asks;
	const bool bBid = Order.Side == EDAMarketSide::Buy;

	// First position whose order should come after the new one.
	int32 Low = 0;
	int32 High = Side.Num();
	while (Low < High)
	{
		const int32 Mid = Low + (High - Low) / 2;
		const FDAMarketOrder* Existing = Orders.Find(Side[Mid]);
		const bool bExistingFirst = Existing && (bBid ? BidBefore(*Existing, Order) : AskBefore(*Existing, Order));
		if (bExistingFirst)
		{
			Low = Mid + 1;
		}
		else
		{
			High = Mid;
		}
	}
	Side.Insert(Order.OrderId, Low);
}

void FDARegionalMarket::RemoveFromBook(const FDAMarketOrder& Order)
{
	if (FDAMarketItemBook* Book = Books.Find(Order.ItemId))
	{
		TArray<int64>& Side = Order.Side == EDAMarketSide::Buy ? Book->Bids : Book->Asks;
		Side.RemoveSingle(Order.OrderId);
	}
}

void FDARegionalMarket::RemoveOrder(int64 OrderId)
{
	const FDAMarketOrder* Order = Orders.Find(OrderId);
	if (!Order)
	{
		return;
	}
	RemoveFromBook(*Order);
	if (TArray<int64>* Owned = OrdersByTrader.Find(Order->Owner))
	{
		Owned->RemoveSingle(OrderId);
		if (Owned->IsEmpty())
		{
			OrdersByTrader.Remove(Order->Owner);
		}
	}
	Orders.Remove(OrderId);
}

void FDARegionalMarket::RebuildIndexes()
{
	OrdersByTrader.Reset();
	TArray<const FDAMarketOrder*> Sorted;
	Sorted.Reserve(Orders.Num());
	for (const TPair<int64, FDAMarketOrder>& Pair : Orders)
	{
		Sorted.Add(&Pair.Value);
	}
	Sorted.Sort([](const FDAMarketOrder& A, const FDAMarketOrder& B) { return A.Sequence < B.Sequence; });
	for (const FDAMarketOrder* Order : Sorted)
	{
		OrdersByTrader.FindOrAdd(Order->Owner).Add(Order->OrderId);
	}
}

// ---- Queries ----

int32 FDARegionalMarket::NumOrdersOf(const FDATraderId& Trader) const
{
	const TArray<int64>* Owned = OrdersByTrader.Find(Trader);
	return Owned ? Owned->Num() : 0;
}

TArray<FDAMarketOrder> FDARegionalMarket::GetOrdersOf(const FDATraderId& Trader) const
{
	TArray<FDAMarketOrder> Out;
	if (const TArray<int64>* Owned = OrdersByTrader.Find(Trader))
	{
		Out.Reserve(Owned->Num());
		for (const int64 OrderId : *Owned)
		{
			if (const FDAMarketOrder* Order = Orders.Find(OrderId))
			{
				Out.Add(*Order);
			}
		}
	}
	return Out;
}

FDAMarketItemSummary FDARegionalMarket::GetItemSummary(FName ItemId, int32 Depth) const
{
	FDAMarketItemSummary Out;
	Out.RegionId = RegionId;
	Out.ItemId = ItemId;

	const FDAMarketItemBook* Book = Books.Find(ItemId);
	if (!Book)
	{
		return Out;
	}
	Out.LastTradePrice = Book->LastTradePrice;
	Out.TradedQuantity = Book->TradedQuantity;

	const int32 MaxLevels = FMath::Clamp(Depth, 0, MaxSummaryDepth);
	auto Aggregate = [this, MaxLevels](const TArray<int64>& Side, TArray<FDAMarketPriceLevel>& Levels)
	{
		for (const int64 OrderId : Side)
		{
			const FDAMarketOrder* Order = Orders.Find(OrderId);
			if (!Order)
			{
				continue;
			}
			if (Levels.Num() == 0 || Levels.Last().UnitPrice != Order->UnitPrice)
			{
				if (Levels.Num() >= MaxLevels)
				{
					break;
				}
				Levels.AddDefaulted_GetRef().UnitPrice = Order->UnitPrice;
			}
			Levels.Last().Quantity += Order->Remaining;
			Levels.Last().OrderCount += 1;
		}
	};
	Aggregate(Book->Bids, Out.Bids);
	Aggregate(Book->Asks, Out.Asks);
	return Out;
}

TArray<FDAMarketListing> FDARegionalMarket::GetListings(int32 Offset, int32 Count) const
{
	TArray<FName> ItemIds;
	Books.GetKeys(ItemIds);
	ItemIds.Sort([](const FName& A, const FName& B) { return A.LexicalLess(B); });

	TArray<FDAMarketListing> Out;
	const int32 Start = FMath::Max(0, Offset);
	const int32 End = FMath::Min(ItemIds.Num(), Start + FMath::Clamp(Count, 0, MaxListingsPerQuery));
	for (int32 Index = Start; Index < End; ++Index)
	{
		const FDAMarketItemBook& Book = Books.FindChecked(ItemIds[Index]);
		FDAMarketListing& Listing = Out.AddDefaulted_GetRef();
		Listing.ItemId = ItemIds[Index];
		Listing.LastTradePrice = Book.LastTradePrice;
		if (Book.Bids.Num() > 0)
		{
			if (const FDAMarketOrder* Best = Orders.Find(Book.Bids[0]))
			{
				Listing.BestBid = Best->UnitPrice;
			}
		}
		if (Book.Asks.Num() > 0)
		{
			if (const FDAMarketOrder* Best = Orders.Find(Book.Asks[0]))
			{
				Listing.BestAsk = Best->UnitPrice;
			}
		}
	}
	return Out;
}

int64 FDARegionalMarket::GetEscrowedCoins() const
{
	int64 Total = 0;
	for (const TPair<int64, FDAMarketOrder>& Pair : Orders)
	{
		Total += Pair.Value.GetEscrowedCoins();
	}
	return Total;
}

int64 FDARegionalMarket::GetClaimedCoins() const
{
	int64 Total = 0;
	for (const TPair<FDATraderId, FDAMarketClaims>& Pair : Claims)
	{
		Total += Pair.Value.Coins;
	}
	return Total;
}

int64 FDARegionalMarket::GetEscrowedItems(FName ItemId) const
{
	int64 Total = 0;
	for (const TPair<int64, FDAMarketOrder>& Pair : Orders)
	{
		if (Pair.Value.Side == EDAMarketSide::Sell && Pair.Value.ItemId == ItemId)
		{
			Total += Pair.Value.Remaining;
		}
	}
	return Total;
}

bool FDARegionalMarket::CheckInvariants(FString* OutError) const
{
	using namespace DARegionalMarketPrivate;

	auto Fail = [OutError](const FString& Message)
	{
		if (OutError)
		{
			*OutError = Message;
		}
		return false;
	};

	int32 InBooks = 0;
	for (const TPair<FName, FDAMarketItemBook>& Pair : Books)
	{
		for (int32 SideIndex = 0; SideIndex < 2; ++SideIndex)
		{
			const bool bBid = SideIndex == 0;
			const TArray<int64>& Side = bBid ? Pair.Value.Bids : Pair.Value.Asks;
			for (int32 Index = 0; Index < Side.Num(); ++Index)
			{
				const FDAMarketOrder* Order = Orders.Find(Side[Index]);
				if (!Order)
				{
					return Fail(FString::Printf(TEXT("Book %s lists missing order %lld"), *Pair.Key.ToString(), Side[Index]));
				}
				if (Order->ItemId != Pair.Key || (Order->Side == EDAMarketSide::Buy) != bBid)
				{
					return Fail(FString::Printf(TEXT("Order %lld is in the wrong book or side"), Order->OrderId));
				}
				if (Order->Remaining <= 0 || Order->Remaining > Order->Quantity)
				{
					return Fail(FString::Printf(TEXT("Order %lld has a bad remaining quantity"), Order->OrderId));
				}
				if (Order->Marks.Num() > (bBid ? 0 : Order->Remaining))
				{
					return Fail(FString::Printf(TEXT("Order %lld holds more maker's marks than items"), Order->OrderId));
				}
				if (Index > 0)
				{
					const FDAMarketOrder* Previous = Orders.Find(Side[Index - 1]);
					if (Previous && !(bBid ? BidBefore(*Previous, *Order) : AskBefore(*Previous, *Order)))
					{
						return Fail(FString::Printf(TEXT("Book %s is out of priority order at %d"), *Pair.Key.ToString(), Index));
					}
				}
				++InBooks;
			}
		}

		// A book must never be left crossed: the best bid is always below the best ask.
		if (Pair.Value.Bids.Num() > 0 && Pair.Value.Asks.Num() > 0)
		{
			const FDAMarketOrder* BestBid = Orders.Find(Pair.Value.Bids[0]);
			const FDAMarketOrder* BestAsk = Orders.Find(Pair.Value.Asks[0]);
			if (BestBid && BestAsk && BestBid->UnitPrice >= BestAsk->UnitPrice)
			{
				return Fail(FString::Printf(TEXT("Book %s is crossed"), *Pair.Key.ToString()));
			}
		}
	}
	if (InBooks != Orders.Num())
	{
		return Fail(FString::Printf(TEXT("%d orders but %d book entries"), Orders.Num(), InBooks));
	}

	int32 Indexed = 0;
	for (const TPair<FDATraderId, TArray<int64>>& Pair : OrdersByTrader)
	{
		for (const int64 OrderId : Pair.Value)
		{
			const FDAMarketOrder* Order = Orders.Find(OrderId);
			if (!Order || Order->Owner != Pair.Key)
			{
				return Fail(FString::Printf(TEXT("Trader index is wrong for order %lld"), OrderId));
			}
			++Indexed;
		}
	}
	if (Indexed != Orders.Num())
	{
		return Fail(TEXT("Trader index does not cover every order"));
	}
	for (const TPair<FDATraderId, FDAMarketClaims>& Pair : Claims)
	{
		if (Pair.Value.Items.ContainsByPredicate([](const FDAMarketClaimItem& Item) { return Item.Marks.Num() > Item.Count; }))
		{
			return Fail(FString::Printf(TEXT("Claims of %s hold more maker's marks than items"), *Pair.Key.ToString()));
		}
	}
	return true;
}
