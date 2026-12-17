// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Market/DARegionalMarket.h"
#include "Persistence/DAMarketConservation.h"
#include "Persistence/DASaveRecords.h"

namespace DAMarketPersistencePrivate
{
	bool SetError(FString* OutError, const FString& Message)
	{
		if (OutError)
		{
			*OutError = Message;
		}
		return false;
	}

	bool CheckedAdd(int64& InOut, int64 Value)
	{
		if (Value < 0 || InOut > MAX_int64 - Value)
		{
			return false;
		}
		InOut += Value;
		return true;
	}

	bool NameLess(FName A, FName B)
	{
		return A.ToString().Compare(B.ToString(), ESearchCase::CaseSensitive) < 0;
	}

	bool TraderLess(const FDATraderId& A, const FDATraderId& B)
	{
		if (A.Kind != B.Kind)
		{
			return static_cast<uint8>(A.Kind) < static_cast<uint8>(B.Kind);
		}
		return NameLess(A.Key, B.Key);
	}

	void ToSortedList(const TMap<FName, int64>& Totals, TArray<FDAMarketClaimItem>& Out)
	{
		Out.Reset(Totals.Num());
		for (const TPair<FName, int64>& Pair : Totals)
		{
			if (Pair.Value != 0)
			{
				Out.Emplace(Pair.Key, Pair.Value);
			}
		}
		Out.Sort([](const FDAMarketClaimItem& A, const FDAMarketClaimItem& B) { return NameLess(A.ItemId, B.ItemId); });
	}

	bool ListsMatch(const TCHAR* What, const TArray<FDAMarketClaimItem>& Expected, const TArray<FDAMarketClaimItem>& Actual, FString* OutError)
	{
		if (Expected.Num() != Actual.Num())
		{
			return SetError(OutError, FString::Printf(TEXT("%s: %d item kinds saved, %d found"), What, Expected.Num(), Actual.Num()));
		}
		for (int32 Index = 0; Index < Expected.Num(); ++Index)
		{
			if (Expected[Index].ItemId != Actual[Index].ItemId || Expected[Index].Count != Actual[Index].Count)
			{
				return SetError(OutError, FString::Printf(TEXT("%s: saved %s x%lld, found %s x%lld"), What,
					*Expected[Index].ItemId.ToString(), Expected[Index].Count, *Actual[Index].ItemId.ToString(), Actual[Index].Count));
			}
		}
		return true;
	}
}

// ---- Conservation ----

bool FDAMarketConservation::ComputeLedger(TConstArrayView<FDAMarketOrder> Orders, TConstArrayView<FDAMarketClaimsEntry> Claims, FDAMarketLedger& OutLedger, FString* OutError)
{
	using namespace DAMarketPersistencePrivate;

	OutLedger = FDAMarketLedger();
	OutLedger.OrderCount = Orders.Num();

	TMap<FName, int64> EscrowedItems;
	for (const FDAMarketOrder& Order : Orders)
	{
		if (Order.Remaining < 0 || Order.UnitPrice < 0)
		{
			return SetError(OutError, FString::Printf(TEXT("order %lld has a negative price or quantity"), Order.OrderId));
		}
		if (Order.Side == EDAMarketSide::Buy)
		{
			if (Order.Remaining > 0 && Order.UnitPrice > MAX_int64 / Order.Remaining)
			{
				return SetError(OutError, FString::Printf(TEXT("order %lld escrow overflows"), Order.OrderId));
			}
			if (!CheckedAdd(OutLedger.EscrowedCoins, Order.UnitPrice * Order.Remaining))
			{
				return SetError(OutError, TEXT("escrowed coin total overflows"));
			}
		}
		else if (!CheckedAdd(EscrowedItems.FindOrAdd(Order.ItemId), Order.Remaining))
		{
			return SetError(OutError, TEXT("escrowed item total overflows"));
		}
	}

	TMap<FName, int64> ClaimItems;
	for (const FDAMarketClaimsEntry& Entry : Claims)
	{
		if (!CheckedAdd(OutLedger.ClaimCoins, Entry.Claims.Coins))
		{
			return SetError(OutError, FString::Printf(TEXT("claim coin for %s is negative or overflows"), *Entry.Trader.ToString()));
		}
		for (const FDAMarketClaimItem& Item : Entry.Claims.Items)
		{
			if (!CheckedAdd(ClaimItems.FindOrAdd(Item.ItemId), Item.Count))
			{
				return SetError(OutError, FString::Printf(TEXT("claim items for %s are negative or overflow"), *Entry.Trader.ToString()));
			}
		}
	}

	ToSortedList(EscrowedItems, OutLedger.EscrowedItems);
	ToSortedList(ClaimItems, OutLedger.ClaimItems);
	return true;
}

bool FDAMarketConservation::LedgersMatch(const FDAMarketLedger& Expected, const FDAMarketLedger& Actual, FString* OutError)
{
	using namespace DAMarketPersistencePrivate;

	if (Expected.OrderCount != Actual.OrderCount)
	{
		return SetError(OutError, FString::Printf(TEXT("%d orders saved, %d found"), Expected.OrderCount, Actual.OrderCount));
	}
	if (Expected.EscrowedCoins != Actual.EscrowedCoins)
	{
		return SetError(OutError, FString::Printf(TEXT("escrowed coin: saved %lld, found %lld"), Expected.EscrowedCoins, Actual.EscrowedCoins));
	}
	if (Expected.ClaimCoins != Actual.ClaimCoins)
	{
		return SetError(OutError, FString::Printf(TEXT("claim coin: saved %lld, found %lld"), Expected.ClaimCoins, Actual.ClaimCoins));
	}
	return ListsMatch(TEXT("escrowed items"), Expected.EscrowedItems, Actual.EscrowedItems, OutError)
		&& ListsMatch(TEXT("claim items"), Expected.ClaimItems, Actual.ClaimItems, OutError);
}

bool FDAMarketConservation::VerifyRecord(const FDAMarketSaveRecord& Record, FString* OutError)
{
	FDAMarketLedger Computed;
	if (!ComputeLedger(Record.Orders, Record.Claims, Computed, OutError))
	{
		return false;
	}
	return LedgersMatch(Record.Ledger, Computed, OutError);
}

bool FDAMarketConservation::VerifyMarketAgainstRecord(const FDARegionalMarket& Market, const FDAMarketSaveRecord& Record, FString* OutError)
{
	using namespace DAMarketPersistencePrivate;

	if (Market.NumOpenOrders() != Record.Ledger.OrderCount)
	{
		return SetError(OutError, FString::Printf(TEXT("%d orders saved, %d in the market"), Record.Ledger.OrderCount, Market.NumOpenOrders()));
	}
	if (Market.GetEscrowedCoins() != Record.Ledger.EscrowedCoins)
	{
		return SetError(OutError, FString::Printf(TEXT("escrowed coin: saved %lld, market holds %lld"), Record.Ledger.EscrowedCoins, Market.GetEscrowedCoins()));
	}
	for (const FDAMarketClaimItem& Item : Record.Ledger.EscrowedItems)
	{
		if (Market.GetEscrowedItems(Item.ItemId) != Item.Count)
		{
			return SetError(OutError, FString::Printf(TEXT("escrowed %s: saved %lld, market holds %lld"), *Item.ItemId.ToString(), Item.Count, Market.GetEscrowedItems(Item.ItemId)));
		}
	}

	int64 ClaimCoins = 0;
	TMap<FName, int64> ClaimItems;
	for (const FDAMarketClaimsEntry& Entry : Record.Claims)
	{
		const FDAMarketClaims* Held = Market.FindClaims(Entry.Trader);
		if (!Held || Held->Coins != Entry.Claims.Coins)
		{
			return SetError(OutError, FString::Printf(TEXT("claims of %s were not restored"), *Entry.Trader.ToString()));
		}
		CheckedAdd(ClaimCoins, Held->Coins);
		for (const FDAMarketClaimItem& Item : Entry.Claims.Items)
		{
			if (Held->CountItem(Item.ItemId) != Item.Count)
			{
				return SetError(OutError, FString::Printf(TEXT("claim of %s for %s was not restored"), *Item.ItemId.ToString(), *Entry.Trader.ToString()));
			}
			CheckedAdd(ClaimItems.FindOrAdd(Item.ItemId), Item.Count);
		}
	}
	TArray<FDAMarketClaimItem> ClaimList;
	ToSortedList(ClaimItems, ClaimList);
	if (ClaimCoins != Record.Ledger.ClaimCoins)
	{
		return SetError(OutError, FString::Printf(TEXT("claim coin: saved %lld, market holds %lld"), Record.Ledger.ClaimCoins, ClaimCoins));
	}
	return ListsMatch(TEXT("claim items"), Record.Ledger.ClaimItems, ClaimList, OutError);
}

// ---- Export ----

bool FDARegionalMarket::ExportSaveRecord(FDAMarketSaveRecord& Record, int32* OutSkippedOrders, int32* OutSkippedClaims, FString* OutError) const
{
	using namespace DAMarketPersistencePrivate;

	Record = FDAMarketSaveRecord();
	Record.RegionId = RegionId;
	Record.NextOrderId = NextOrderId;
	Record.NextSequence = NextSequence;
	Record.ListingFeesCollected = ListingFeesCollected;
	Record.SalesTaxCollected = SalesTaxCollected;

	int32 SkippedOrders = 0;
	Record.Orders.Reserve(Orders.Num());
	for (const TPair<int64, FDAMarketOrder>& Pair : Orders)
	{
		if (!Pair.Value.Owner.IsPersistable())
		{
			++SkippedOrders;
			continue;
		}
		Record.Orders.Add(Pair.Value);
	}
	Record.Orders.Sort([](const FDAMarketOrder& A, const FDAMarketOrder& B) { return A.Sequence < B.Sequence; });

	int32 SkippedClaims = 0;
	for (const TPair<FDATraderId, FDAMarketClaims>& Pair : Claims)
	{
		if (Pair.Value.IsEmpty())
		{
			continue;
		}
		if (!Pair.Key.IsPersistable())
		{
			++SkippedClaims;
			continue;
		}
		FDAMarketClaimsEntry& Entry = Record.Claims.AddDefaulted_GetRef();
		Entry.Trader = Pair.Key;
		Entry.Claims = Pair.Value;
		Entry.Claims.Items.Sort([](const FDAMarketClaimItem& A, const FDAMarketClaimItem& B) { return NameLess(A.ItemId, B.ItemId); });
	}
	Record.Claims.Sort([](const FDAMarketClaimsEntry& A, const FDAMarketClaimsEntry& B) { return TraderLess(A.Trader, B.Trader); });

	for (const TPair<FName, FDAMarketItemBook>& Pair : Books)
	{
		if (Pair.Value.LastTradePrice != 0 || Pair.Value.TradedQuantity != 0)
		{
			FDAMarketItemStats& Stats = Record.ItemStats.AddDefaulted_GetRef();
			Stats.ItemId = Pair.Key;
			Stats.LastTradePrice = Pair.Value.LastTradePrice;
			Stats.TradedQuantity = Pair.Value.TradedQuantity;
		}
	}
	Record.ItemStats.Sort([](const FDAMarketItemStats& A, const FDAMarketItemStats& B) { return NameLess(A.ItemId, B.ItemId); });

	if (OutSkippedOrders)
	{
		*OutSkippedOrders = SkippedOrders;
	}
	if (OutSkippedClaims)
	{
		*OutSkippedClaims = SkippedClaims;
	}
	return FDAMarketConservation::ComputeLedger(Record.Orders, Record.Claims, Record.Ledger, OutError);
}

// ---- Import ----

bool FDARegionalMarket::ImportSaveRecord(const FDAMarketSaveRecord& Record, const FDAMarketTuning& InTuning, FDARegionalMarket& OutMarket, FString* OutError)
{
	using namespace DAMarketPersistencePrivate;

	if (Record.RegionId.IsNone())
	{
		return SetError(OutError, TEXT("market record has no region"));
	}
	if (Record.NextOrderId < 1 || Record.NextSequence < 1 || Record.ListingFeesCollected < 0 || Record.SalesTaxCollected < 0)
	{
		return SetError(OutError, TEXT("market counters or fee totals are out of range"));
	}

	// The ledger must match the orders and claims as written, before anything is built from them.
	if (!FDAMarketConservation::VerifyRecord(Record, OutError))
	{
		return false;
	}

	FDARegionalMarket Market;
	Market.Initialize(Record.RegionId, InTuning);
	Market.NextOrderId = Record.NextOrderId;
	Market.NextSequence = Record.NextSequence;
	Market.ListingFeesCollected = Record.ListingFeesCollected;
	Market.SalesTaxCollected = Record.SalesTaxCollected;

	TSet<int64> Sequences;
	for (const FDAMarketOrder& Order : Record.Orders)
	{
		// Hard caps only: the region's tuning may have been tightened since the order was placed, and the
		// order is still owed its escrow.
		if (Order.OrderId < 1 || Order.OrderId >= Record.NextOrderId || Order.Sequence < 1 || Order.Sequence >= Record.NextSequence)
		{
			return SetError(OutError, FString::Printf(TEXT("order %lld has an ID or sequence outside the saved counters"), Order.OrderId));
		}
		if (!Order.Owner.IsPersistable() || Order.ItemId.IsNone())
		{
			return SetError(OutError, FString::Printf(TEXT("order %lld has no stable owner or no item"), Order.OrderId));
		}
		if (Order.UnitPrice < 1 || Order.UnitPrice > HardMaxUnitPrice || Order.Quantity < 1 || Order.Quantity > HardMaxQuantity
			|| Order.Remaining < 1 || Order.Remaining > Order.Quantity)
		{
			return SetError(OutError, FString::Printf(TEXT("order %lld has a price or quantity out of range"), Order.OrderId));
		}
		if (Market.Orders.Contains(Order.OrderId))
		{
			return SetError(OutError, FString::Printf(TEXT("order %lld appears twice"), Order.OrderId));
		}
		bool bSequenceTaken = false;
		Sequences.Add(Order.Sequence, &bSequenceTaken);
		if (bSequenceTaken)
		{
			return SetError(OutError, FString::Printf(TEXT("order %lld reuses sequence %lld"), Order.OrderId, Order.Sequence));
		}
		Market.Orders.Add(Order.OrderId, Order);
		Market.InsertIntoBook(Order);
	}

	for (const FDAMarketClaimsEntry& Entry : Record.Claims)
	{
		if (!Entry.Trader.IsPersistable())
		{
			return SetError(OutError, TEXT("a claim has no stable owner"));
		}
		if (Market.Claims.Contains(Entry.Trader))
		{
			return SetError(OutError, FString::Printf(TEXT("claims of %s appear twice"), *Entry.Trader.ToString()));
		}
		if (Entry.Claims.Coins < 0)
		{
			return SetError(OutError, FString::Printf(TEXT("claims of %s hold negative coin"), *Entry.Trader.ToString()));
		}
		FDAMarketClaims Claims;
		Claims.Coins = Entry.Claims.Coins;
		for (const FDAMarketClaimItem& Item : Entry.Claims.Items)
		{
			if (Item.ItemId.IsNone() || Item.Count <= 0)
			{
				return SetError(OutError, FString::Printf(TEXT("claims of %s hold a bad item entry"), *Entry.Trader.ToString()));
			}
			if (Claims.CountItem(Item.ItemId) > 0)
			{
				return SetError(OutError, FString::Printf(TEXT("claims of %s list %s twice"), *Entry.Trader.ToString(), *Item.ItemId.ToString()));
			}
			Claims.Items.Add(Item);
		}
		if (!Claims.IsEmpty())
		{
			Market.Claims.Add(Entry.Trader, MoveTemp(Claims));
		}
	}

	for (const FDAMarketItemStats& Stats : Record.ItemStats)
	{
		if (Stats.ItemId.IsNone() || Stats.LastTradePrice < 0 || Stats.TradedQuantity < 0)
		{
			return SetError(OutError, TEXT("item trade stats are out of range"));
		}
		FDAMarketItemBook& Book = Market.Books.FindOrAdd(Stats.ItemId);
		Book.LastTradePrice = Stats.LastTradePrice;
		Book.TradedQuantity = Stats.TradedQuantity;
	}

	Market.RebuildIndexes();

	FString InvariantError;
	if (!Market.CheckInvariants(&InvariantError))
	{
		return SetError(OutError, FString::Printf(TEXT("restored market is inconsistent: %s"), *InvariantError));
	}
	if (!FDAMarketConservation::VerifyMarketAgainstRecord(Market, Record, OutError))
	{
		return false;
	}

	OutMarket = MoveTemp(Market);
	return true;
}
