// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Perishables/DAPerishables.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"

void FDAPerishableLedger::Reconcile(FName ItemId, int32 HeldCount, double NowHours)
{
	const int32 Tracked = CountTracked(ItemId);
	if (HeldCount > Tracked)
	{
		FDAPerishableBatch Batch;
		Batch.ItemId = ItemId;
		Batch.Count = HeldCount - Tracked;
		Batch.AcquiredWorldHours = NowHours;
		Batches.Add(Batch);
		return;
	}
	int32 ToForget = Tracked - HeldCount;
	// Batches are appended in time order, so walking forward takes the oldest first.
	for (int32 Index = 0; Index < Batches.Num() && ToForget > 0;)
	{
		FDAPerishableBatch& Batch = Batches[Index];
		if (Batch.ItemId != ItemId)
		{
			++Index;
			continue;
		}
		const int32 Take = FMath::Min(Batch.Count, ToForget);
		Batch.Count -= Take;
		ToForget -= Take;
		if (Batch.Count <= 0)
		{
			Batches.RemoveAt(Index);
		}
		else
		{
			++Index;
		}
	}
}

int32 FDAPerishableLedger::TakeExpired(FName ItemId, double NowHours, double ShelfLifeHours)
{
	int32 Expired = 0;
	for (int32 Index = 0; Index < Batches.Num();)
	{
		const FDAPerishableBatch& Batch = Batches[Index];
		if (Batch.ItemId == ItemId && NowHours - Batch.AcquiredWorldHours >= ShelfLifeHours)
		{
			Expired += Batch.Count;
			Batches.RemoveAt(Index);
		}
		else
		{
			++Index;
		}
	}
	return Expired;
}

int32 FDAPerishableLedger::CountTracked(FName ItemId) const
{
	int32 Count = 0;
	for (const FDAPerishableBatch& Batch : Batches)
	{
		if (Batch.ItemId == ItemId)
		{
			Count += Batch.Count;
		}
	}
	return Count;
}

double FDAPerishableLedger::HoursUntilNextSpoil(FName ItemId, double NowHours, double ShelfLifeHours) const
{
	for (const FDAPerishableBatch& Batch : Batches)
	{
		if (Batch.ItemId == ItemId)
		{
			return FMath::Max(0.0, Batch.AcquiredWorldHours + ShelfLifeHours - NowHours);
		}
	}
	return -1.0;
}

FDASpoilResult FDAPerishables::Process(const FDAItemCatalog& Catalog, FDAInventory& Inventory, FDAPerishableLedger& Ledger, double NowHours)
{
	FDASpoilResult Result;

	// Every perishable item the inventory holds or the ledger still remembers (it may have just run out).
	TArray<FName, TInlineAllocator<8>> Ids;
	for (const FDAInventorySlot& Slot : Inventory.Slots)
	{
		if (!Slot.IsEmpty())
		{
			const UDAItemDefinition* Def = Catalog.FindItemDefinition(Slot.ItemId);
			if (Def && Def->IsPerishable())
			{
				Ids.AddUnique(Slot.ItemId);
			}
		}
	}
	for (const FDAPerishableBatch& Batch : Ledger.Batches)
	{
		Ids.AddUnique(Batch.ItemId);
	}

	for (const FName ItemId : Ids)
	{
		const UDAItemDefinition* Def = Catalog.FindItemDefinition(ItemId);
		if (!Def || !Def->IsPerishable())
		{
			Ledger.Reconcile(ItemId, 0, NowHours);
			continue;
		}
		Ledger.Reconcile(ItemId, Inventory.CountItem(ItemId), NowHours);
		const int32 Expired = Ledger.TakeExpired(ItemId, NowHours, Def->SpoilsAfterWorldHours);
		if (Expired <= 0)
		{
			continue;
		}

		const TArray<FDAItemAmount> Remove = {FDAItemAmount(ItemId, Expired)};
		const bool bHasSpoiledForm = !Def->SpoilsInto.IsNone() && Catalog.FindItemDefinition(Def->SpoilsInto);
		bool bDone = false;
		if (bHasSpoiledForm)
		{
			const TArray<FDAItemAmount> Add = {FDAItemAmount(Def->SpoilsInto, Expired)};
			bDone = Inventory.Exchange(Catalog, Remove, Add) == EDAInventoryResult::Success;
		}
		// No spoiled form, or it will not fit: it rots away.
		if (!bDone)
		{
			bDone = Inventory.RemoveItem(ItemId, Expired) == EDAInventoryResult::Success;
		}
		if (bDone)
		{
			Result.Spoiled.Emplace(ItemId, Expired);
			Result.bChanged = true;
		}
		else
		{
			// Should not happen (the ledger matched the count a moment ago). Put the units back so the next pass retries.
			Ledger.Reconcile(ItemId, Inventory.CountItem(ItemId), NowHours);
		}
	}
	return Result;
}
