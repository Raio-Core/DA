// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAEquipmentPersistence.h"
#include "Items/DAEquipment.h"
#include "Items/DAInventory.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemProvenancePersistence.h"
#include "Persistence/DASaveCodec.h"

namespace DAEquipmentPersistencePrivate
{
	/** Two names (at least a 4-byte length each), u8, i32: what every version has. */
	constexpr int32 MinEntryBytes = 4 + 1 + 4 + 4;

	int32 FindSlot(const FDAEquipmentLayout& Layout, const FDASavedGear& Saved)
	{
		if (Layout.IsValidSlot(Saved.SlotIndex) && Layout.Slots[Saved.SlotIndex].SlotName == Saved.SlotName)
		{
			return Saved.SlotIndex;
		}
		return Layout.Slots.IndexOfByPredicate([&Saved](const FDAEquipmentSlotDefinition& Slot) { return Slot.SlotName == Saved.SlotName; });
	}

	/** Weight must already be off. */
	bool PutInBags(const FDAItemCatalog& Catalog, FDAInventory& Bags, const FDASavedGear& Saved)
	{
		FDAInventorySlot Item(Saved.ItemId, 1, Saved.Wear);
		Item.Provenance = Saved.Provenance;
		if (Catalog.FindItemDefinition(Saved.ItemId))
		{
			return Bags.AddStack(Catalog, Item) == EDAInventoryResult::Success;
		}
		// Unknown items can't go through the stacking rules, so they take an empty slot as they are.
		FDAInventorySlot* Empty = Bags.Slots.FindByPredicate([](const FDAInventorySlot& Slot) { return Slot.IsEmpty(); });
		if (!Empty)
		{
			return false;
		}
		*Empty = MoveTemp(Item);
		return true;
	}
}

bool DAEquipmentPersistence::IsSlotSaved(const TMap<FName, bool>& SlotSwitches, FName SlotName)
{
	const bool* Switch = SlotSwitches.Find(SlotName);
	return !Switch || *Switch;
}

TArray<FDASavedGear> DAEquipmentPersistence::Capture(const FDAEquipment& Equipment, const FDAEquipmentLayout& Layout, const TMap<FName, bool>& SlotSwitches)
{
	TArray<FDASavedGear> Gear;
	for (int32 Index = 0; Index < Equipment.NumSlots() && Layout.IsValidSlot(Index); ++Index)
	{
		const FName SlotName = Layout.Slots[Index].SlotName;
		if (!Equipment.IsSlotEmpty(Index) && IsSlotSaved(SlotSwitches, SlotName))
		{
			FDASavedGear& Saved = Gear.AddDefaulted_GetRef();
			Saved.SlotName = SlotName;
			Saved.SlotIndex = Index;
			Saved.ItemId = Equipment.GetItem(Index);
			Saved.Wear = Equipment.GetWear(Index);
			Saved.Provenance = Equipment.GetProvenance(Index);
		}
	}
	return Gear;
}

void DAEquipmentPersistence::Write(const TArray<FDASavedGear>& Gear, TArray<uint8>& OutData)
{
	FDASaveWriter Writer;
	Writer.WriteU32(static_cast<uint32>(Gear.Num()));
	for (const FDASavedGear& Saved : Gear)
	{
		Writer.WriteName(Saved.SlotName);
		Writer.WriteU8(static_cast<uint8>(Saved.SlotIndex));
		Writer.WriteName(Saved.ItemId);
		Writer.WriteI32(Saved.Wear);
		Writer.WriteBool(Saved.Provenance.IsSet());
		if (Saved.Provenance.IsSet())
		{
			DAItemProvenancePersistence::Write(Writer, Saved.Provenance);
		}
	}
	OutData = MoveTemp(Writer.GetBuffer());
}

bool DAEquipmentPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDASavedGear>& OutGear, FString& OutError)
{
	if (SavedVersion < 1 || SavedVersion > SectionVersion)
	{
		OutError = FString::Printf(TEXT("equipment section version %u is not 1 to %u"), SavedVersion, SectionVersion);
		return false;
	}
	FDASaveReader Reader(Data);
	int32 Count = 0;
	if (!Reader.ReadCount(Count, DAEquipmentPersistencePrivate::MinEntryBytes) || Count > FDAEquipmentLayout::MaxSlots)
	{
		OutError = TEXT("equipment: bad count");
		return false;
	}
	TArray<FDASavedGear> Loaded;
	Loaded.Reserve(Count);
	for (int32 Index = 0; Index < Count; ++Index)
	{
		FDASavedGear Saved;
		uint8 SlotIndex = 0;
		Reader.ReadName(Saved.SlotName);
		Reader.ReadU8(SlotIndex);
		Reader.ReadName(Saved.ItemId);
		Reader.ReadI32(Saved.Wear);
		bool bMarked = false;
		if (SavedVersion >= 2)
		{
			Reader.ReadBool(bMarked);
		}
		if (Reader.HasFailed() || (bMarked && !DAItemProvenancePersistence::Read(Reader, Saved.Provenance)))
		{
			OutError = TEXT("equipment: truncated or damaged");
			return false;
		}
		Saved.SlotIndex = SlotIndex;
		if (Saved.ItemId.IsNone() || Saved.Wear < 0 || Saved.SlotIndex >= FDAEquipmentLayout::MaxSlots)
		{
			OutError = FString::Printf(TEXT("equipment: bad entry %d"), Index);
			return false;
		}
		if (Loaded.ContainsByPredicate([&Saved](const FDASavedGear& Other) { return Other.SlotIndex == Saved.SlotIndex; }))
		{
			OutError = FString::Printf(TEXT("equipment: slot %d listed twice"), Saved.SlotIndex);
			return false;
		}
		Loaded.Add(Saved);
	}
	if (!Reader.IsAtEnd())
	{
		OutError = TEXT("equipment: trailing bytes");
		return false;
	}
	OutGear = MoveTemp(Loaded);
	return true;
}

bool DAEquipmentPersistence::Restore(const TArray<FDASavedGear>& Gear, const FDAItemCatalog& Catalog, const FDAEquipmentLayout& Layout,
	FDAEquipment& Equipment, FDAInventory& Inventory, FString& OutError)
{
	using namespace DAEquipmentPersistencePrivate;

	FDAEquipment Worn;
	Worn.Initialize(Layout);
	FDAInventory Bags = Inventory;
	Bags.MaxWeight = 0.f; // A lowered limit never costs an item. The real one is put back below.

	auto PutOn = [&Worn](int32 Slot, const FDASavedGear& Saved)
	{
		Worn.Items[Slot] = Saved.ItemId;
		Worn.SetWear(Slot, Saved.Wear);
		Worn.SetProvenance(Slot, Saved.Provenance);
	};

	// Everything that still belongs where it was goes first, so nothing that doesn't can take its place.
	TArray<FDASavedGear> Displaced;
	for (const FDASavedGear& Saved : Gear)
	{
		const int32 Slot = FindSlot(Layout, Saved);
		const bool bFits = Worn.IsValidSlot(Slot) && Worn.IsSlotEmpty(Slot)
			&& (!Catalog.FindItemDefinition(Saved.ItemId) || FDAEquipment::CanItemGoInSlot(Catalog, Layout, Saved.ItemId, Slot) == EDAEquipmentResult::Success);
		if (bFits)
		{
			PutOn(Slot, Saved);
		}
		else
		{
			Displaced.Add(Saved);
		}
	}

	for (const FDASavedGear& Saved : Displaced)
	{
		if (PutInBags(Catalog, Bags, Saved))
		{
			continue;
		}
		const int32 Slot = FindSlot(Layout, Saved);
		if (!Worn.IsValidSlot(Slot) || !Worn.IsSlotEmpty(Slot))
		{
			OutError = FString::Printf(TEXT("equipment: no slot and no bag space for %s from slot %s"), *Saved.ItemId.ToString(), *Saved.SlotName.ToString());
			return false;
		}
		PutOn(Slot, Saved);
	}

	Bags.MaxWeight = Inventory.MaxWeight;
	Inventory = MoveTemp(Bags);
	Equipment = MoveTemp(Worn);
	return true;
}
