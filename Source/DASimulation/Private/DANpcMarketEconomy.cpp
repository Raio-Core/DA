// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DANpcMarketEconomy.h"
#include "Market/DAMarketTypes.h"

void FDANpcRegionTradeState::BeginVisit(double SimTimeSeconds)
{
	const int64 Day = static_cast<int64>(FMath::FloorToDouble(FMath::Max(0.0, SimTimeSeconds) / SimSecondsPerDay));
	if (Day != DayIndex)
	{
		DayIndex = Day;
		CoinsCommitted = 0;
		UnitsListed.Reset();
		UnitsBid.Reset();
	}
}

int64 FDANpcRegionTradeState::ObservePrice(FName ItemId, const FDAMarketItemSummary& Summary)
{
	FDANpcItemPriceMemory& Memory = Prices.FindOrAdd(ItemId);
	if (Summary.TradedQuantity > Memory.SeenTradedQuantity && Summary.LastTradePrice > 0)
	{
		// A quarter of the way per new look: one odd trade moves NPCs a little, a run of trades moves them a lot.
		Memory.Smoothed = Memory.Smoothed <= 0 ? Summary.LastTradePrice : (Memory.Smoothed * 3 + Summary.LastTradePrice) / 4;
	}
	// A restored or reset book can report less than we saw; follow it so new trades count again.
	Memory.SeenTradedQuantity = Summary.TradedQuantity;
	return Memory.Smoothed;
}

int64 FDANpcRegionTradeState::GetSmoothedPrice(FName ItemId) const
{
	const FDANpcItemPriceMemory* Memory = Prices.Find(ItemId);
	return Memory ? Memory->Smoothed : 0;
}
