// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DARecipeDefinition.h"

namespace DAInventoryPrivate
{
	/** Weight comparisons tolerate float rounding from summing many items. */
	constexpr float WeightTolerance = 1.e-3f;
}

void FDAInventory::Initialize(int32 NumSlots, float InMaxWeight)
{
	Slots.Reset();
	Slots.SetNum(FMath::Clamp(NumSlots, 0, MaxSlotCount));
	MaxWeight = FMath::Max(0.f, InMaxWeight);
}

int32 FDAInventory::CountItem(FName ItemId) const
{
	if (ItemId.IsNone())
	{
		return 0;
	}
	int64 Total = 0;
	for (const FDAInventorySlot& Slot : Slots)
	{
		if (!Slot.IsEmpty() && Slot.ItemId == ItemId)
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

EDAInventoryResult FDAInventory::CanAddItem(const FDAItemCatalog& Catalog, FName ItemId, int32 Count) const
{
	FDAInventory Copy = *this;
	return Copy.AddItem(Catalog, ItemId, Count);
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

EDAInventoryResult FDAInventory::AddItem(const FDAItemCatalog& Catalog, FName ItemId, int32 Count)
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

	// Check room before touching anything.
	int64 Room = 0;
	for (const FDAInventorySlot& Slot : Slots)
	{
		if (Slot.IsEmpty())
		{
			Room += MaxStack;
		}
		else if (Slot.ItemId == ItemId && !Slot.HasProvenance())
		{
			// A marked slot is one particular item: it never takes more on top, even if the item later stacks.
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
		if (!Slot.IsEmpty() && Slot.ItemId == ItemId && !Slot.HasProvenance() && Slot.Count < MaxStack)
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
			Slot.Clear();
			Slot.ItemId = ItemId;
			Slot.Count = Moved;
			Remaining -= Moved;
		}
	}

	check(Remaining == 0);
	return EDAInventoryResult::Success;
}

EDAInventoryResult FDAInventory::RemoveItem(FName ItemId, int32 Count)
{
	if (!IsValidRequestCount(Count))
	{
		return EDAInventoryResult::InvalidCount;
	}
	if (ItemId.IsNone() || CountItem(ItemId) < Count)
	{
		return EDAInventoryResult::NotEnoughItems;
	}

	// Pass 0 takes unmarked copies, pass 1 marked ones, each last slots first. With no marks this is one pass.
	int32 Remaining = Count;
	for (int32 Pass = 0; Pass < 2 && Remaining > 0; ++Pass)
	{
		const bool bMarkedPass = Pass == 1;
		for (int32 Index = Slots.Num() - 1; Index >= 0 && Remaining > 0; --Index)
		{
			FDAInventorySlot& Slot = Slots[Index];
			if (Slot.IsEmpty() || Slot.ItemId != ItemId || Slot.HasProvenance() != bMarkedPass)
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

	// Different item in the target: only a whole-stack swap is allowed.
	if (!Target.IsEmpty() && Target.ItemId != Source.ItemId)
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

	// A marked stack never merges onto another stack, marked or not: each mark belongs to one item.
	if (TargetCount > 0 && (Target.HasProvenance() || Source.HasProvenance()))
	{
		return EDAInventoryResult::NotEnoughSpace;
	}

	const bool bWholeStack = Count == Source.Count;
	if (TargetCount == 0)
	{
		Target.Clear();
	}
	Target.ItemId = Source.ItemId;
	Target.Count = TargetCount + Count;
	if (bWholeStack)
	{
		// The mark goes with the item. A split leaves it on the part that stays.
		Target.Provenance = Source.Provenance;
	}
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
		return AddItem(Catalog, Stack.ItemId, Stack.Count);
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
