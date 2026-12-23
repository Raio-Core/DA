// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Merchant/DAMerchantLogic.h"
#include "Economy/DACoinPurse.h"
#include "Items/DAInventory.h"

namespace DAMerchantLogicPrivate
{
	/** Count x UnitPrice, or -1 if it would pass the coin cap (and so cannot be paid by anyone). */
	int64 SafeTotal(int32 Count, int64 UnitPrice)
	{
		if (Count <= 0 || UnitPrice <= 0 || UnitPrice > FDACoinPurse::MaxCoins / Count)
		{
			return -1;
		}
		return UnitPrice * Count;
	}

	EDAMerchantResult FromInventory(EDAInventoryResult Result)
	{
		switch (Result)
		{
		case EDAInventoryResult::Success:        return EDAMerchantResult::Ok;
		case EDAInventoryResult::NotEnoughItems: return EDAMerchantResult::MissingItems;
		case EDAInventoryResult::InvalidCount:   return EDAMerchantResult::BadCount;
		case EDAInventoryResult::UnknownItem:    return EDAMerchantResult::InvalidLine;
		default:                                 return EDAMerchantResult::NoRoom;
		}
	}

	bool CheckCount(const FDAMerchantPurseRules& Rules, int32 Count)
	{
		return Count > 0 && Count <= FMath::Clamp(Rules.MaxUnitsPerTrade, 1, 1000);
	}
}

FString FDAMerchantLogic::Validate(TConstArrayView<FDAMerchantLine> Lines, const FDAMerchantPurseRules& Rules)
{
	if (Rules.StartingCoins < 0 || Rules.IncomeCap < 0 || Rules.IncomePerWorldHour < 0.f)
	{
		return TEXT("purse numbers must not be negative");
	}
	TArray<FName> Seen;
	for (int32 Index = 0; Index < Lines.Num(); ++Index)
	{
		const FDAMerchantLine& Line = Lines[Index];
		if (Line.ItemId.IsNone())
		{
			return FString::Printf(TEXT("line %d has no item"), Index);
		}
		if (Seen.Contains(Line.ItemId))
		{
			return FString::Printf(TEXT("line %d repeats %s"), Index, *Line.ItemId.ToString());
		}
		Seen.Add(Line.ItemId);
		if (Line.BuyPrice < 0 || Line.SellPrice < 0 || Line.Stock < 0 || Line.MaxStock < 0 || Line.RestockTo < 0 || Line.RestockPerWorldHour < 0.f)
		{
			return FString::Printf(TEXT("line %d (%s) has a negative number"), Index, *Line.ItemId.ToString());
		}
		if (Line.BuyPrice > 0 && Line.SellPrice > 0 && Line.BuyPrice >= Line.SellPrice)
		{
			return FString::Printf(TEXT("line %d (%s) buys at %lld but sells at %lld; buying must be cheaper than selling"),
				Index, *Line.ItemId.ToString(), Line.BuyPrice, Line.SellPrice);
		}
		if (Line.BuyPrice == 0 && Line.SellPrice == 0)
		{
			return FString::Printf(TEXT("line %d (%s) neither buys nor sells"), Index, *Line.ItemId.ToString());
		}
	}
	return FString();
}

FDAMerchantState FDAMerchantLogic::MakeInitial(TConstArrayView<FDAMerchantLine> Lines, const FDAMerchantPurseRules& Rules)
{
	FDAMerchantState State;
	State.Lines.Reserve(Lines.Num());
	for (const FDAMerchantLine& Configured : Lines)
	{
		FDAMerchantLine& Line = State.Lines.Emplace_GetRef(Configured);
		Line.Stock = FMath::Max(0, Line.Stock);
		Line.RestockProgress = 0.0;
	}
	State.Coins = FMath::Clamp<int64>(Rules.StartingCoins, 0, FDACoinPurse::MaxCoins);
	State.IncomeProgress = 0.0;
	return State;
}

EDAMerchantResult FDAMerchantLogic::PlayerBuys(const FDAItemCatalog& Catalog, const FDAMerchantPurseRules& Rules, FDAMerchantState& Merchant,
	int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, FDAInventory& Bag, int64& PlayerCoins, int64& OutTotal)
{
	using namespace DAMerchantLogicPrivate;
	OutTotal = 0;
	if (!Merchant.Lines.IsValidIndex(LineIndex))
	{
		return EDAMerchantResult::InvalidLine;
	}
	if (!CheckCount(Rules, Count))
	{
		return EDAMerchantResult::BadCount;
	}
	const FDAMerchantLine& Line = Merchant.Lines[LineIndex];
	if (Line.SellPrice <= 0)
	{
		return EDAMerchantResult::NotForSale;
	}
	if (ExpectedUnitPrice != Line.SellPrice)
	{
		return EDAMerchantResult::PriceChanged;
	}
	if (Line.Stock < Count)
	{
		return EDAMerchantResult::OutOfStock;
	}
	const int64 Total = SafeTotal(Count, Line.SellPrice);
	if (Total < 0 || PlayerCoins < Total)
	{
		return EDAMerchantResult::CannotAfford;
	}
	if (Total > FDACoinPurse::MaxCoins - Merchant.Coins)
	{
		// The merchant's purse would overflow; vanishingly rare, but never round coin away.
		return EDAMerchantResult::MerchantCannotAfford;
	}

	// Bag first: it is the only step that can fail for room.
	const EDAInventoryResult Added = Bag.AddItem(Catalog, Line.ItemId, Count);
	if (Added != EDAInventoryResult::Success)
	{
		return FromInventory(Added);
	}
	PlayerCoins -= Total;
	Merchant.Coins += Total;
	Merchant.Lines[LineIndex].Stock -= Count;
	OutTotal = Total;
	return EDAMerchantResult::Ok;
}

EDAMerchantResult FDAMerchantLogic::PlayerSells(const FDAItemCatalog& Catalog, const FDAMerchantPurseRules& Rules, FDAMerchantState& Merchant,
	int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, FDAInventory& Bag, int64& PlayerCoins, int64 PlayerCoinRoom, int64& OutTotal)
{
	using namespace DAMerchantLogicPrivate;
	OutTotal = 0;
	if (!Merchant.Lines.IsValidIndex(LineIndex))
	{
		return EDAMerchantResult::InvalidLine;
	}
	if (!CheckCount(Rules, Count))
	{
		return EDAMerchantResult::BadCount;
	}
	const FDAMerchantLine& Line = Merchant.Lines[LineIndex];
	if (Line.BuyPrice <= 0)
	{
		return EDAMerchantResult::NotWanted;
	}
	if (ExpectedUnitPrice != Line.BuyPrice)
	{
		return EDAMerchantResult::PriceChanged;
	}
	if (static_cast<int64>(Line.Stock) + Count > Line.MaxStock)
	{
		return EDAMerchantResult::StockFull;
	}
	const int64 Total = SafeTotal(Count, Line.BuyPrice);
	if (Total < 0 || Merchant.Coins < Total)
	{
		return EDAMerchantResult::MerchantCannotAfford;
	}
	if (Total > PlayerCoinRoom || Total > FDACoinPurse::MaxCoins - PlayerCoins)
	{
		return EDAMerchantResult::PurseFull;
	}
	// Shelves hold a count, not items, so a worn one sold and bought back would come back mended: as new only.
	if (Bag.CountUnwornItem(Line.ItemId) < Count)
	{
		return EDAMerchantResult::MissingItems;
	}
	const EDAInventoryResult Removed = Bag.RemoveUnwornItem(Line.ItemId, Count);
	if (Removed != EDAInventoryResult::Success)
	{
		return FromInventory(Removed);
	}
	Merchant.Coins -= Total;
	PlayerCoins += Total;
	Merchant.Lines[LineIndex].Stock += Count;
	OutTotal = Total;
	return EDAMerchantResult::Ok;
}

void FDAMerchantLogic::AdvanceTime(FDAMerchantState& Merchant, const FDAMerchantPurseRules& Rules, double WorldHours)
{
	if (!(WorldHours > 0.0))
	{
		return;
	}
	// A server that was off for a year must not dump a year of goods at once: one day's worth at most per call.
	const double Hours = FMath::Min(WorldHours, 24.0);

	for (FDAMerchantLine& Line : Merchant.Lines)
	{
		if (Line.Stock >= Line.RestockTo || Line.RestockPerWorldHour <= 0.f)
		{
			Line.RestockProgress = 0.0;
			continue;
		}
		Line.RestockProgress += Hours * Line.RestockPerWorldHour;
		const int32 Whole = static_cast<int32>(FMath::Min(FMath::FloorToDouble(Line.RestockProgress), static_cast<double>(Line.RestockTo - Line.Stock)));
		Line.Stock += Whole;
		Line.RestockProgress -= Whole;
		if (Line.Stock >= Line.RestockTo)
		{
			Line.RestockProgress = 0.0;
		}
	}

	if (Merchant.Coins >= Rules.IncomeCap || Rules.IncomePerWorldHour <= 0.f)
	{
		Merchant.IncomeProgress = 0.0;
		return;
	}
	Merchant.IncomeProgress += Hours * Rules.IncomePerWorldHour;
	const int64 Whole = static_cast<int64>(FMath::Min(FMath::FloorToDouble(Merchant.IncomeProgress), static_cast<double>(Rules.IncomeCap - Merchant.Coins)));
	Merchant.Coins += Whole;
	Merchant.IncomeProgress -= static_cast<double>(Whole);
	if (Merchant.Coins >= Rules.IncomeCap)
	{
		Merchant.IncomeProgress = 0.0;
	}
}

void FDAMerchantLogic::ApplySaved(FDAMerchantState& Current, const FDAMerchantState& Saved, int32& OutDroppedUnits)
{
	OutDroppedUnits = 0;
	// Lines the save does not know (added since) keep their configured starting stock.
	for (const FDAMerchantLine& SavedLine : Saved.Lines)
	{
		FDAMerchantLine* Line = Current.Lines.FindByPredicate([&SavedLine](const FDAMerchantLine& Candidate) { return Candidate.ItemId == SavedLine.ItemId; });
		if (!Line)
		{
			OutDroppedUnits += FMath::Max(0, SavedLine.Stock);
			continue;
		}
		Line->Stock = FMath::Max(0, SavedLine.Stock);
		Line->RestockProgress = FMath::Clamp(SavedLine.RestockProgress, 0.0, 1.0);
	}
	Current.Coins = FMath::Clamp<int64>(Saved.Coins, 0, FDACoinPurse::MaxCoins);
	Current.IncomeProgress = FMath::Clamp(Saved.IncomeProgress, 0.0, 1.0);
}
