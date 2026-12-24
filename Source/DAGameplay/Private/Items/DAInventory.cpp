// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"

namespace DAInventoryPrivate
{
	/** Weight comparisons tolerate float rounding from summing many items. */
	constexpr float WeightTolerance = 1.e-3f;

	/** Which copy of an item is spent first: unmarked ones, then marked ones from crude to masterwork. */
	int32 SpendRank(const FDAInventorySlot& Slot)
	{
		return Slot.HasProvenance() ? 1 + static_cast<int32>(Slot.Provenance.Quality) : 0;
	}
	constexpr int32 MaxSpendRank = 1 + static_cast<int32>(EDACraftQualityTier::Masterwork);
	/** Slot holds ItemId, worn by exactly Wear when that is set. */
	bool Matches(const FDAInventorySlot& Slot, FName ItemId, const TOptional<int32>& Wear)
	{
		return !Slot.IsEmpty() && Slot.ItemId == ItemId && (!Wear.IsSet() || FMath::Max(0, Slot.Wear) == Wear.GetValue());
	}
}

void FDAInventory::Initialize(int32 NumSlots, float InMaxWeight)
{
	Slots.Reset();
	Slots.SetNum(FMath::Clamp(NumSlots, 0, MaxSlotCount));
	MaxWeight = FMath::Max(0.f, InMaxWeight);
}

bool FDAInventory::Matches(const FDAInventorySlot& Slot, FName ItemId, EFilter Filter)
{
	return !Slot.IsEmpty() && Slot.ItemId == ItemId
		&& (Filter == EFilter::Any || Slot.Wear <= 0)
		&& (Filter != EFilter::Plain || !Slot.HasProvenance());
}

int32 FDAInventory::FindMarkedCopy(FName ItemId, const FGuid& InstanceId) const
{
	return !InstanceId.IsValid() ? INDEX_NONE : Slots.IndexOfByPredicate([ItemId, &InstanceId](const FDAInventorySlot& Slot)
	{
		return Matches(Slot, ItemId, EFilter::Any) && Slot.Provenance.InstanceId == InstanceId;
	});
}

int32 FDAInventory::CountMatching(FName ItemId, TOptional<int32> Wear) const
{
	if (ItemId.IsNone())
	{
		return 0;
	}
	int64 Total = 0;
	for (const FDAInventorySlot& Slot : Slots)
	{
		if (DAInventoryPrivate::Matches(Slot, ItemId, Wear))
		{
			Total += Slot.Count;
		}
	}
	return static_cast<int32>(FMath::Min<int64>(Total, MAX_int32));
}

int32 FDAInventory::CountMatching(FName ItemId, EFilter Filter) const
{
	if (ItemId.IsNone())
	{
		return 0;
	}
	int64 Total = 0;
	for (const FDAInventorySlot& Slot : Slots)
	{
		if (Matches(Slot, ItemId, Filter))
		{
			Total += Slot.Count;
		}
	}
	return static_cast<int32>(FMath::Min<int64>(Total, MAX_int32));
}

float FDAInventory::GetTotalWeight(const FDAItemCatalog& Catalog) const
{
	double Total = 0.0;
	for (const FDAInventorySlot& Slot : Slots)
	{
		if (Slot.IsEmpty())
		{
			continue;
		}
		if (const UDAItemDefinition* Def = Catalog.FindItemDefinition(Slot.ItemId))
		{
			Total += static_cast<double>(Def->Weight) * Slot.Count;
		}
	}
	return static_cast<float>(Total);
}

bool FDAInventory::HasItems(TConstArrayView<FDAItemAmount> Amounts) const
{
	// Sum per item first, so two entries for the same item are checked together.
	TMap<FName, int64> Needed;
	for (const FDAItemAmount& Amount : Amounts)
	{
		if (Amount.Count <= 0)
		{
			return false;
		}
		Needed.FindOrAdd(Amount.GetItemId()) += Amount.Count;
	}
	for (const TPair<FName, int64>& Pair : Needed)
	{
		if (CountItem(Pair.Key) < Pair.Value)
		{
			return false;
		}
	}
	return true;
}

EDAInventoryResult FDAInventory::CanAddItem(const FDAItemCatalog& Catalog, FName ItemId, int32 Count, int32 Wear) const
{
	FDAInventory Copy = *this;
	return Copy.AddItem(Catalog, ItemId, Count, Wear);
}

EDAInventoryResult FDAInventory::CanExchange(const FDAItemCatalog& Catalog, TConstArrayView<FDAItemAmount> ToRemove, TConstArrayView<FDAItemAmount> ToAdd) const
{
	FDAInventory Copy = *this;
	return Copy.Exchange(Catalog, ToRemove, ToAdd);
}

EDAInventoryResult FDAInventory::CanCraft(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe) const
{
	FDAInventory Copy = *this;
	return Copy.Craft(Catalog, Recipe);
}

EDAInventoryResult FDAInventory::AddItem(const FDAItemCatalog& Catalog, FName ItemId, int32 Count, int32 Wear)
{
	if (!IsValidRequestCount(Count))
	{
		return EDAInventoryResult::InvalidCount;
	}
	const UDAItemDefinition* Def = ItemId.IsNone() ? nullptr : Catalog.FindItemDefinition(ItemId);
	if (!Def)
	{
		return EDAInventoryResult::UnknownItem;
	}
	const int32 MaxStack = FMath::Max(1, Def->MaxStack);
	Wear = FMath::Max(0, Wear);

	// Check room before touching anything.
	int64 Room = 0;
	for (const FDAInventorySlot& Slot : Slots)
	{
		if (Slot.IsEmpty())
		{
			Room += MaxStack;
		}
		else if (Slot.StacksWith(ItemId, Wear))
		{
			Room += FMath::Max(0, MaxStack - Slot.Count);
		}
	}
	if (Room < Count)
	{
		return EDAInventoryResult::NotEnoughSpace;
	}

	if (MaxWeight > 0.f)
	{
		const double NewWeight = static_cast<double>(GetTotalWeight(Catalog)) + static_cast<double>(Def->Weight) * Count;
		if (NewWeight > MaxWeight + DAInventoryPrivate::WeightTolerance)
		{
			return EDAInventoryResult::OverWeight;
		}
	}

	int32 Remaining = Count;

	// Top up existing stacks first.
	for (FDAInventorySlot& Slot : Slots)
	{
		if (Remaining == 0)
		{
			break;
		}
		if (Slot.StacksWith(ItemId, Wear) && Slot.Count < MaxStack)
		{
			const int32 Moved = FMath::Min(Remaining, MaxStack - Slot.Count);
			Slot.Count += Moved;
			Remaining -= Moved;
		}
	}

	// Then fill empty slots in order.
	for (FDAInventorySlot& Slot : Slots)
	{
		if (Remaining == 0)
		{
			break;
		}
		if (Slot.IsEmpty())
		{
			const int32 Moved = FMath::Min(Remaining, MaxStack);
			Slot = FDAInventorySlot(ItemId, Moved, Wear);
			Remaining -= Moved;
		}
	}

	check(Remaining == 0);
	return EDAInventoryResult::Success;
}

EDAInventoryResult FDAInventory::RemoveMatching(FName ItemId, int32 Count, TOptional<int32> Wear)
{
	if (!IsValidRequestCount(Count))
	{
		return EDAInventoryResult::InvalidCount;
	}
	if (ItemId.IsNone() || CountMatching(ItemId, Wear) < Count)
	{
		return EDAInventoryResult::NotEnoughItems;
	}
	int32 Remaining = Count;
	for (int32 Rank = 0; Rank <= DAInventoryPrivate::MaxSpendRank && Remaining > 0; ++Rank)
	{
		for (int32 Index = Slots.Num() - 1; Index >= 0 && Remaining > 0; --Index)
		{
			FDAInventorySlot& Slot = Slots[Index];
			if (Slot.IsEmpty() || Slot.ItemId != ItemId || DAInventoryPrivate::SpendRank(Slot) != Rank )
			{
				continue;
			}
			if (Wear.IsSet() && Slot.Wear != Wear.GetValue())
			{
				continue;
			}
			const int32 Taken = FMath::Min(Remaining, Slot.Count);
			Slot.Count -= Taken;
			Remaining -= Taken;
			if (Slot.Count <= 0)
			{
				Slot.Clear();
			}
		}
	}
	check(Remaining == 0);
	return EDAInventoryResult::Success;
}

EDAInventoryResult FDAInventory::RemoveMatching(FName ItemId, int32 Count, EFilter Filter, TArray<FDAItemProvenance>* OutMarks)
{
	if (!IsValidRequestCount(Count))
	{
		return EDAInventoryResult::InvalidCount;
	}
	if (ItemId.IsNone() || CountMatching(ItemId, Filter) < Count)
	{
		return EDAInventoryResult::NotEnoughItems;
	}
	int32 Remaining = Count;
	for (int32 Rank = 0; Rank <= DAInventoryPrivate::MaxSpendRank && Remaining > 0; ++Rank)
	{
		for (int32 Index = Slots.Num() - 1; Index >= 0 && Remaining > 0; --Index)
		{
			FDAInventorySlot& Slot = Slots[Index];
			if (!Matches(Slot, ItemId, Filter) || DAInventoryPrivate::SpendRank(Slot) != Rank)
			{
				continue;
			}
			if (OutMarks && Slot.HasProvenance())
			{
				OutMarks->Add(Slot.Provenance);
			}
			const int32 Taken = FMath::Min(Remaining, Slot.Count);
			Slot.Count -= Taken;
			Remaining -= Taken;
			if (Slot.Count <= 0)
			{
				Slot.Clear();
			}
		}
	}
	check(Remaining == 0);
	return EDAInventoryResult::Success;
}

EDAInventoryResult FDAInventory::Transfer(const FDAItemCatalog& Catalog, FDAInventory& From, FDAInventory& To, FName ItemId, int32 Count)
{
	if (!IsValidRequestCount(Count))
	{
		return EDAInventoryResult::InvalidCount;
	}
	if (From.CountItem(ItemId) < Count)
	{
		return EDAInventoryResult::NotEnoughItems;
	}

	FDAInventory WorkingFrom = From;
	FDAInventory WorkingTo = To;
	int32 Remaining = Count;
	for (int32 Index = WorkingFrom.Slots.Num() - 1; Index >= 0 && Remaining > 0; --Index)
	{
		FDAInventorySlot Stack = WorkingFrom.Slots[Index];
		if (Stack.IsEmpty() || Stack.ItemId != ItemId)
		{
			continue;
		}
		const int32 Taken = FMath::Min(Remaining, Stack.Count);
		Stack.Count = Taken;
		const EDAInventoryResult Added = WorkingTo.AddStack(Catalog, Stack);
		if (Added != EDAInventoryResult::Success)
		{
			return Added;
		}
		WorkingFrom.RemoveFromSlot(Index, Taken);
		Remaining -= Taken;
	}

	check(Remaining == 0);
	From = MoveTemp(WorkingFrom);
	To = MoveTemp(WorkingTo);
	return EDAInventoryResult::Success;
}

EDAInventoryResult FDAInventory::RemoveFromSlot(int32 SlotIndex, int32 Count)
{
	if (!IsValidSlot(SlotIndex))
	{
		return EDAInventoryResult::InvalidSlot;
	}
	if (!IsValidRequestCount(Count))
	{
		return EDAInventoryResult::InvalidCount;
	}
	FDAInventorySlot& Slot = Slots[SlotIndex];
	if (Slot.IsEmpty() || Slot.Count < Count)
	{
		return EDAInventoryResult::NotEnoughItems;
	}

	Slot.Count -= Count;
	if (Slot.Count <= 0)
	{
		Slot.Clear();
	}
	return EDAInventoryResult::Success;
}

EDAInventoryResult FDAInventory::MoveItem(const FDAItemCatalog& Catalog, int32 FromSlot, int32 ToSlot, int32 Count)
{
	if (!IsValidSlot(FromSlot) || !IsValidSlot(ToSlot) || FromSlot == ToSlot)
	{
		return EDAInventoryResult::InvalidSlot;
	}
	if (!IsValidRequestCount(Count))
	{
		return EDAInventoryResult::InvalidCount;
	}

	FDAInventorySlot& Source = Slots[FromSlot];
	FDAInventorySlot& Target = Slots[ToSlot];
	if (Source.IsEmpty() || Source.Count < Count)
	{
		return EDAInventoryResult::NotEnoughItems;
	}

	// Something in the target that can't take these (another item, other wear, a maker's mark): only a whole-stack swap is allowed.
	if (!Target.IsEmpty() && (Source.HasProvenance() || !Target.StacksWith(Source.ItemId, Source.Wear)))
	{
		if (Count != Source.Count)
		{
			return EDAInventoryResult::SlotOccupied;
		}
		Swap(Source, Target);
		return EDAInventoryResult::Success;
	}

	const UDAItemDefinition* Def = Catalog.FindItemDefinition(Source.ItemId);
	if (!Def)
	{
		// Retired items can still be removed, but not rearranged into new stacks.
		return EDAInventoryResult::UnknownItem;
	}
	const int32 MaxStack = FMath::Max(1, Def->MaxStack);
	const int32 TargetCount = Target.IsEmpty() ? 0 : Target.Count;
	if (TargetCount + Count > MaxStack)
	{
		return EDAInventoryResult::NotEnoughSpace;
	}

	if (Count == Source.Count && TargetCount == 0)
	{
		Swap(Source, Target); // The whole stack, mark and all.
		return EDAInventoryResult::Success;
	}
	Target = FDAInventorySlot(Source.ItemId, TargetCount + Count, Source.Wear);
	Source.Count -= Count;
	if (Source.Count <= 0)
	{
		Source.Clear();
	}
	return EDAInventoryResult::Success;
}

EDAInventoryResult FDAInventory::Exchange(const FDAItemCatalog& Catalog, TConstArrayView<FDAItemAmount> ToRemove, TConstArrayView<FDAItemAmount> ToAdd)
{
	// Work on a copy and commit only if every step succeeds.
	FDAInventory Working = *this;

	for (const FDAItemAmount& Amount : ToRemove)
	{
		if (Amount.Item.PrimaryAssetType != UDAItemDefinition::ItemAssetType)
		{
			return EDAInventoryResult::UnknownItem;
		}
		const EDAInventoryResult Result = Working.RemoveItem(Amount.GetItemId(), Amount.Count);
		if (Result != EDAInventoryResult::Success)
		{
			return Result;
		}
	}

	for (const FDAItemAmount& Amount : ToAdd)
	{
		if (Amount.Item.PrimaryAssetType != UDAItemDefinition::ItemAssetType)
		{
			return EDAInventoryResult::UnknownItem;
		}
		const EDAInventoryResult Result = Working.AddItem(Catalog, Amount.GetItemId(), Amount.Count);
		if (Result != EDAInventoryResult::Success)
		{
			return Result;
		}
	}

	*this = MoveTemp(Working);
	return EDAInventoryResult::Success;
}

EDAInventoryResult FDAInventory::Craft(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe)
{
	if (!Recipe.IsWellFormed())
	{
		return EDAInventoryResult::UnknownRecipe;
	}
	return Exchange(Catalog, Recipe.Inputs, Recipe.Outputs);
}

EDAInventoryResult FDAInventory::CraftWithProvenance(const FDAItemCatalog& Catalog, const UDARecipeDefinition& Recipe, const FDAItemProvenance& Stamp)
{
	if (!Stamp.IsSet())
	{
		return Craft(Catalog, Recipe);
	}
	if (!Recipe.IsWellFormed())
	{
		return EDAInventoryResult::UnknownRecipe;
	}

	// Inputs out and plain outputs in through Exchange; marked outputs one by one after. All on a copy.
	TArray<FDAItemAmount> PlainOutputs;
	TArray<FDAItemAmount> MarkedOutputs;
	for (const FDAItemAmount& Amount : Recipe.Outputs)
	{
		const UDAItemDefinition* Def = Amount.Item.PrimaryAssetType == UDAItemDefinition::ItemAssetType
			? Catalog.FindItemDefinition(Amount.GetItemId()) : nullptr;
		if (Def && FDAItemProvenanceRules::CanCarryProvenance(*Def) && IsValidRequestCount(Amount.Count) && Amount.Count <= MaxSlotCount)
		{
			MarkedOutputs.Add(Amount);
		}
		else
		{
			PlainOutputs.Add(Amount);
		}
	}

	FDAInventory Working = *this;
	const EDAInventoryResult Exchanged = Working.Exchange(Catalog, Recipe.Inputs, PlainOutputs);
	if (Exchanged != EDAInventoryResult::Success)
	{
		return Exchanged;
	}
	int32 CopyIndex = 0;
	for (const FDAItemAmount& Amount : MarkedOutputs)
	{
		for (int32 Unit = 0; Unit < Amount.Count; ++Unit)
		{
			FDAInventorySlot Stack(Amount.GetItemId(), 1);
			Stack.Provenance = FDAItemProvenanceRules::ForCopy(Stamp, CopyIndex++);
			const EDAInventoryResult Added = Working.AddStack(Catalog, Stack);
			if (Added != EDAInventoryResult::Success)
			{
				return Added;
			}
		}
	}
	*this = MoveTemp(Working);
	return EDAInventoryResult::Success;
}

EDAInventoryResult FDAInventory::AddStack(const FDAItemCatalog& Catalog, const FDAInventorySlot& Stack)
{
	if (Stack.IsEmpty())
	{
		return EDAInventoryResult::InvalidCount;
	}
	const UDAItemDefinition* Def = Catalog.FindItemDefinition(Stack.ItemId);
	const bool bKeepMark = Stack.HasProvenance() && Stack.Count == 1 && Def && FDAItemProvenanceRules::CanCarryProvenance(*Def);
	if (!bKeepMark)
	{
		return AddItem(Catalog, Stack.ItemId, Stack.Count, Stack.Wear);
	}

	FDAInventorySlot* Target = Slots.FindByPredicate([](const FDAInventorySlot& Slot) { return Slot.IsEmpty(); });
	if (!Target)
	{
		return EDAInventoryResult::NotEnoughSpace;
	}
	if (MaxWeight > 0.f)
	{
		const double NewWeight = static_cast<double>(GetTotalWeight(Catalog)) + static_cast<double>(Def->Weight);
		if (NewWeight > MaxWeight + DAInventoryPrivate::WeightTolerance)
		{
			return EDAInventoryResult::OverWeight;
		}
	}
	*Target = Stack;
	FDAItemProvenanceRules::Sanitize(Target->Provenance);
	return EDAInventoryResult::Success;
}

bool FDAInventory::RecordProvenanceEvent(int32 SlotIndex, const FDAProvenanceEvent& Event)
{
	if (!IsValidSlot(SlotIndex) || Slots[SlotIndex].IsEmpty() || !Slots[SlotIndex].HasProvenance() || !Event.IsSet())
	{
		return false;
	}
	FDAItemProvenanceRules::RecordEvent(Slots[SlotIndex].Provenance, Event);
	return true;
}
