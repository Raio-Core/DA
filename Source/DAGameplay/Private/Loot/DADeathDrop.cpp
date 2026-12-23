// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Loot/DADeathDrop.h"
#include "Items/DAItemDefinition.h"

// ---- FDADropRandom ----

uint64 FDADropRandom::Next()
{
	// SplitMix64 (Steele, Lea, Flood 2014). Fixed integer arithmetic: identical everywhere.
	State += 0x9E3779B97F4A7C15ull;
	uint64 Z = State;
	Z = (Z ^ (Z >> 30)) * 0xBF58476D1CE4E5B9ull;
	Z = (Z ^ (Z >> 27)) * 0x94D049BB133111EBull;
	return Z ^ (Z >> 31);
}

uint32 FDADropRandom::NextBelow(uint32 Bound)
{
	if (Bound == 0)
	{
		return 0;
	}
	// Multiply-shift on the high 32 bits: bias is at most Bound / 2^32, irrelevant for slot counts.
	const uint64 High = Next() >> 32;
	return static_cast<uint32>((High * static_cast<uint64>(Bound)) >> 32);
}

// ---- FDADeathDropResult ----

int32 FDADeathDropResult::NumItemsDropped() const
{
	int32 Total = 0;
	for (const FDADroppedStack& Drop : Drops)
	{
		Total += Drop.Count;
	}
	return Total;
}

int32 FDADeathDropResult::NumInventoryItemsDropped() const
{
	int32 Total = 0;
	for (const FDADroppedStack& Drop : Drops)
	{
		Total += Drop.bFromEquipment ? 0 : Drop.Count;
	}
	return Total;
}

int32 FDADeathDropResult::NumEquipmentItemsDropped() const
{
	int32 Total = 0;
	for (const FDADroppedStack& Drop : Drops)
	{
		Total += Drop.bFromEquipment ? Drop.Count : 0;
	}
	return Total;
}

// ---- FDADeathDrop ----

int64 FDADeathDrop::ShareOf(int64 Count, int32 BasisPoints)
{
	const int64 Bp = FMath::Clamp(BasisPoints, 0, FDADeathDropRules::FullShareBasisPoints);
	if (Count <= 0 || Bp <= 0)
	{
		return 0;
	}
	// Count is bounded by slots * MaxRequestCount (512 * 1e6), so Count * 10000 fits easily in int64.
	return (Count * Bp + FDADeathDropRules::FullShareBasisPoints / 2) / FDADeathDropRules::FullShareBasisPoints;
}

bool FDADeathDrop::IsItemEligible(const FDAItemCatalog& Catalog, const FDADeathDropRules& Rules, FName ItemId)
{
	if (ItemId.IsNone())
	{
		return false;
	}
	const UDAItemDefinition* Def = Catalog.FindItemDefinition(ItemId);
	if (!Def)
	{
		// Unknown (retired or renamed) items stay with the character rather than vanish into a container no one can use.
		return false;
	}
	return Rules.ExemptItemTags.IsEmpty() || !Def->ItemTags.HasAny(Rules.ExemptItemTags);
}

FDADeathDropResult FDADeathDrop::Compute(const FDAItemCatalog& Catalog, EDAZoneRiskTier Tier, const FDADeathDropRules& Rules,
	const FDAInventory& Inventory, const FDAEquipmentLayout& Layout, const FDAEquipment& Equipment, uint64 Seed)
{
	FDADeathDropResult Result;
	Result.InventoryAfter = Inventory;
	Result.EquipmentAfter = Equipment;

	const int32 InventoryBp = Rules.GetInventoryDropBasisPoints(Tier);
	const int32 EquipmentBp = Rules.GetEquipmentDropBasisPoints(Tier);
	if (InventoryBp <= 0 && EquipmentBp <= 0)
	{
		return Result;
	}

	// One stream, always consumed in the same order (equipment, then inventory), so a seed means one outcome.
	FDADropRandom Random(Seed);

	// ---- Worn gear: pick whole slots ----
	TArray<int32> DroppedEquipSlots;
	if (EquipmentBp > 0 && Equipment.MatchesLayout(Layout))
	{
		TArray<int32> Unprotected;
		Equipment.GetUnprotectedOccupiedSlots(Layout, Unprotected);

		TArray<int32> Eligible;
		for (const int32 SlotIndex : Unprotected)
		{
			// Belt and braces: GetUnprotectedOccupiedSlots already leaves Tether slots out.
			if (!FDAEquipment::IsProtectedSlot(Layout, SlotIndex) && IsItemEligible(Catalog, Rules, Equipment.GetItem(SlotIndex)))
			{
				Eligible.Add(SlotIndex);
			}
		}

		const int32 ToDrop = static_cast<int32>(FMath::Min<int64>(ShareOf(Eligible.Num(), EquipmentBp), Eligible.Num()));
		if (ToDrop >= Eligible.Num())
		{
			DroppedEquipSlots = Eligible;
		}
		else if (ToDrop > 0)
		{
			Random.Shuffle(Eligible);
			for (int32 Index = 0; Index < ToDrop; ++Index)
			{
				DroppedEquipSlots.Add(Eligible[Index]);
			}
		}
		DroppedEquipSlots.Sort();
	}

	// ---- Carried items: a share of every stack, remainders by seed ----
	TArray<int32> InventoryDropCounts;
	InventoryDropCounts.SetNumZeroed(Inventory.NumSlots());
	if (InventoryBp > 0)
	{
		int64 EligibleItems = 0;
		int64 FlooredTotal = 0;
		TArray<int32> HasRemainder;
		for (int32 SlotIndex = 0; SlotIndex < Inventory.NumSlots(); ++SlotIndex)
		{
			const FDAInventorySlot& Slot = Inventory.Slots[SlotIndex];
			if (Slot.IsEmpty() || !IsItemEligible(Catalog, Rules, Slot.ItemId))
			{
				continue;
			}
			const int64 Scaled = static_cast<int64>(Slot.Count) * InventoryBp;
			const int32 Floored = static_cast<int32>(Scaled / FDADeathDropRules::FullShareBasisPoints);
			InventoryDropCounts[SlotIndex] = Floored;
			EligibleItems += Slot.Count;
			FlooredTotal += Floored;
			if (Scaled % FDADeathDropRules::FullShareBasisPoints != 0)
			{
				HasRemainder.Add(SlotIndex);
			}
		}

		// The rounded total minus what the floors already took is never more than the stacks with a remainder.
		int64 StillOwed = ShareOf(EligibleItems, InventoryBp) - FlooredTotal;
		StillOwed = FMath::Clamp<int64>(StillOwed, 0, HasRemainder.Num());
		if (StillOwed > 0)
		{
			Random.Shuffle(HasRemainder);
			for (int32 Index = 0; Index < StillOwed; ++Index)
			{
				++InventoryDropCounts[HasRemainder[Index]];
			}
		}
	}

	// ---- Build the result ----
	for (int32 SlotIndex = 0; SlotIndex < InventoryDropCounts.Num(); ++SlotIndex)
	{
		const int32 Count = InventoryDropCounts[SlotIndex];
		if (Count <= 0)
		{
			continue;
		}
		FDAInventorySlot& Slot = Result.InventoryAfter.Slots[SlotIndex];
		const int32 Taken = FMath::Min(Count, Slot.Count);
		Result.Drops.Emplace(false, SlotIndex, Slot.ItemId, Taken, Slot.Wear, Slot.Provenance);
		Slot.Count -= Taken;
		if (Slot.Count <= 0)
		{
			Slot.Clear();
		}
	}
	for (const int32 SlotIndex : DroppedEquipSlots)
	{
		FName Removed;
		int32 Wear = 0;
		FDAItemProvenance Provenance;
		if (Result.EquipmentAfter.RemoveFromSlot(SlotIndex, Removed, &Wear, &Provenance) == EDAEquipmentResult::Success && !Removed.IsNone())
		{
			Result.Drops.Emplace(true, SlotIndex, Removed, 1, Wear, Provenance);
		}
	}
	return Result;
}
