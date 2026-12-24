// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Merchant/DAMerchantLogic.h"
#include "Crafting/DAQualityEffects.h"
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
		Line.Marks.Reset();
		Line.RestockProgress = 0.0;
	}
	State.Coins = FMath::Clamp<int64>(Rules.StartingCoins, 0, FDACoinPurse::MaxCoins);
	State.IncomeProgress = 0.0;
	return State;
}

EDAMerchantResult FDAMerchantLogic::PlayerBuys(const FDAItemCatalog& Catalog, const FDAMerchantPurseRules& Rules, FDAMerchantState& Merchant,
	int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, FDAInventory& Bag, int64& PlayerCoins, int64& OutTotal, const FGuid& Copy)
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
	if (Copy.IsValid() && Count != 1)
	{
		return EDAMerchantResult::BadCount;
	}
	const FDAItemProvenance* Mark = Line.FindMark(Copy);
	if (Copy.IsValid() ? !Mark : Line.GetPlainStock() < Count)
	{
		return EDAMerchantResult::OutOfStock;
	}
	const int64 UnitPrice = Mark ? FDAQualityEffects::Get().PriceToAsk(Line.SellPrice, *Mark) : Line.SellPrice;
	if (ExpectedUnitPrice != UnitPrice)
	{
		return EDAMerchantResult::PriceChanged;
	}
	const int64 Total = SafeTotal(Count, UnitPrice);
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
	FDAInventorySlot Goods(Line.ItemId, Count);
	if (Mark)
	{
		Goods.Provenance = FDAItemProvenanceRules::SoldOnByTrader(*Mark);
	}
	const EDAInventoryResult Added = Bag.AddStack(Catalog, Goods);
	if (Added != EDAInventoryResult::Success)
	{
		return FromInventory(Added);
	}
	PlayerCoins -= Total;
	Merchant.Coins += Total;
	FDAMerchantLine& Shelf = Merchant.Lines[LineIndex];
	Shelf.Stock -= Count;
	if (Copy.IsValid())
	{
		Shelf.Marks.RemoveAll([&Copy](const FDAItemProvenance& Candidate) { return Candidate.InstanceId == Copy; });
	}
	OutTotal = Total;
	return EDAMerchantResult::Ok;
}

EDAMerchantResult FDAMerchantLogic::PlayerSells(const FDAItemCatalog& Catalog, const FDAMerchantPurseRules& Rules, FDAMerchantState& Merchant,
	int32 LineIndex, int32 Count, int64 ExpectedUnitPrice, FDAInventory& Bag, int64& PlayerCoins, int64 PlayerCoinRoom, int64& OutTotal, const FGuid& Copy)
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
	if (Copy.IsValid() && Count != 1)
	{
		return EDAMerchantResult::BadCount;
	}
	const int32 CopySlot = Bag.FindMarkedCopy(Line.ItemId, Copy);
	if (Copy.IsValid() && CopySlot == INDEX_NONE)
	{
		return EDAMerchantResult::MissingItems;
	}
	const int64 UnitPrice = CopySlot != INDEX_NONE ? FDAQualityEffects::Get().PriceToPay(Line.BuyPrice, Bag.Slots[CopySlot].Provenance) : Line.BuyPrice;
	if (ExpectedUnitPrice != UnitPrice)
	{
		return EDAMerchantResult::PriceChanged;
	}
	if (static_cast<int64>(Line.Stock) + Count > Line.MaxStock)
	{
		return EDAMerchantResult::StockFull;
	}
	const int64 Total = SafeTotal(Count, UnitPrice);
	if (Total < 0 || Merchant.Coins < Total)
	{
		return EDAMerchantResult::MerchantCannotAfford;
	}
	if (Total > PlayerCoinRoom || Total > FDACoinPurse::MaxCoins - PlayerCoins)
	{
		return EDAMerchantResult::PurseFull;
	}
	// Shelves don't keep wear, so a worn one sold and bought back would come back mended: as new only.
	if (CopySlot != INDEX_NONE ? Bag.Slots[CopySlot].Wear > 0 : Bag.CountPlainItem(Line.ItemId) < Count)
	{
		return EDAMerchantResult::MissingItems;
	}
	const FDAItemProvenance Mark = CopySlot != INDEX_NONE ? Bag.Slots[CopySlot].Provenance : FDAItemProvenance();
	const EDAInventoryResult Removed = CopySlot != INDEX_NONE ? Bag.RemoveFromSlot(CopySlot, 1) : Bag.RemovePlainItem(Line.ItemId, Count);
	if (Removed != EDAInventoryResult::Success)
	{
		return FromInventory(Removed);
	}
	Merchant.Coins -= Total;
	PlayerCoins += Total;
	FDAMerchantLine& Shelf = Merchant.Lines[LineIndex];
	Shelf.Stock += Count;
	if (Mark.IsSet())
	{
		Shelf.Marks.Add(Mark);
	}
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
		const int32 PlainStock = Line.GetPlainStock();
		if (PlainStock >= Line.RestockTo || Line.RestockPerWorldHour <= 0.f)
		{
			Line.RestockProgress = 0.0;
			continue;
		}
		Line.RestockProgress += Hours * Line.RestockPerWorldHour;
		const int32 Whole = static_cast<int32>(FMath::Min(FMath::FloorToDouble(Line.RestockProgress), static_cast<double>(Line.RestockTo - PlainStock)));
		Line.Stock += Whole;
		Line.RestockProgress -= Whole;
		if (PlainStock + Whole >= Line.RestockTo)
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
		Line->Marks = SavedLine.Marks;
		if (Line->Marks.Num() > Line->Stock)
		{
			Line->Marks.SetNum(Line->Stock);
		}
		Line->RestockProgress = FMath::Clamp(SavedLine.RestockProgress, 0.0, 1.0);
	}
	Current.Coins = FMath::Clamp<int64>(Saved.Coins, 0, FDACoinPurse::MaxCoins);
	Current.IncomeProgress = FMath::Clamp(Saved.IncomeProgress, 0.0, 1.0);
}
