// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loop/DAUILoopLogic.h"
#include "Items/DAInventory.h"
#include "Items/DARecipeDefinition.h"

FDAUIRecipeRow DAUILoopLogic::MakeRecipeRow(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe, const FDAInventory& Bag)
{
	FDAUIRecipeRow Row;
	Row.RecipeId = Recipe.GetRecipeId();
	Row.Seconds = FMath::Max(0.f, Recipe.CraftSeconds);
	Row.TimesFromStock = Recipe.Inputs.IsEmpty() ? 0 : MAX_int32;
	for (const FDAItemAmount& Input : Recipe.Inputs)
	{
		FDAUIRecipePart Part;
		Part.ItemId = Input.GetItemId();
		Part.Need = Input.Count;
		Part.Have = Bag.CountItem(Part.ItemId);
		Row.Inputs.Add(Part);
		Row.TimesFromStock = Part.Need > 0 ? FMath::Min(Row.TimesFromStock, Part.Have / Part.Need) : 0;
	}
	for (const FDAItemAmount& Output : Recipe.Outputs)
	{
		FDAUIRecipePart Part;
		Part.ItemId = Output.GetItemId();
		Part.Need = Output.Count;
		Part.Have = Bag.CountItem(Part.ItemId);
		Row.Outputs.Add(Part);
	}
	Row.Blocker = Bag.CanCraft(Catalog, Recipe);
	Row.bCanCraft = Row.Blocker == EDAInventoryResult::Success;
	return Row;
}

FDAUIMerchantRow DAUILoopLogic::MakeMerchantRow(int32 LineIndex, const FDAMerchantLine& Line, int32 PlayerHas, int64 PlayerCoins, int64 MerchantCoins, int32 MaxUnitsPerTrade)
{
	FDAUIMerchantRow Row;
	Row.LineIndex = LineIndex;
	Row.ItemId = Line.ItemId;
	Row.BuyPrice = Line.BuyPrice;
	Row.SellPrice = Line.SellPrice;
	Row.Stock = Line.Stock;
	Row.MaxStock = Line.MaxStock;
	Row.PlayerHas = FMath::Max(0, PlayerHas);
	const int64 Cap = FMath::Max(0, MaxUnitsPerTrade);

	if (Line.SellPrice > 0)
	{
		const int64 Affordable = FMath::Max<int64>(0, PlayerCoins) / Line.SellPrice;
		Row.MaxPlayerBuy = static_cast<int32>(FMath::Min3<int64>(FMath::Max(0, Line.Stock), Affordable, Cap));
	}
	if (Line.BuyPrice > 0)
	{
		const int64 Room = FMath::Max<int64>(0, static_cast<int64>(Line.MaxStock) - Line.Stock);
		const int64 Payable = FMath::Max<int64>(0, MerchantCoins) / Line.BuyPrice;
		Row.MaxPlayerSell = static_cast<int32>(FMath::Min(FMath::Min3<int64>(Row.PlayerHas, Room, Payable), Cap));
	}
	return Row;
}

TMap<FName, int32> DAUILoopLogic::CountItems(const FDAInventory& Bag)
{
	TMap<FName, int32> Counts;
	for (const FDAInventorySlot& Slot : Bag.Slots)
	{
		if (!Slot.IsEmpty())
		{
			Counts.FindOrAdd(Slot.ItemId) += Slot.Count;
		}
	}
	return Counts;
}

TArray<FDAUIItemDelta> DAUILoopLogic::DiffCounts(const TMap<FName, int32>& Before, const TMap<FName, int32>& After)
{
	TArray<FDAUIItemDelta> Out;
	for (const TPair<FName, int32>& Pair : After)
	{
		const int32* Old = Before.Find(Pair.Key);
		const int32 Delta = Pair.Value - (Old ? *Old : 0);
		if (Delta != 0)
		{
			Out.Add({Pair.Key, Delta});
		}
	}
	for (const TPair<FName, int32>& Pair : Before)
	{
		if (!After.Contains(Pair.Key) && Pair.Value != 0)
		{
			Out.Add({Pair.Key, -Pair.Value});
		}
	}
	Out.Sort([](const FDAUIItemDelta& A, const FDAUIItemDelta& B)
	{
		if ((A.Delta > 0) != (B.Delta > 0))
		{
			return A.Delta > 0;
		}
		return A.ItemId.LexicalLess(B.ItemId);
	});
	return Out;
}

int32 DAUILoopLogic::ClaimSecondsLeft(double ExclusiveUntilServerTime, double ServerNow)
{
	const double Left = ExclusiveUntilServerTime - ServerNow;
	return Left > 0.0 ? static_cast<int32>(FMath::CeilToDouble(Left)) : 0;
}
