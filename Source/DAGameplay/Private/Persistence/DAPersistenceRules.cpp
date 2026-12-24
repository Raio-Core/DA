// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Persistence/DAPersistenceRules.h"
#include "Economy/DACoinPurse.h"
#include "Items/DAItemDefinition.h"

EDAInventoryResult FDAPersistenceRules::RestoreInventory(FDAInventory& Inventory, TConstArrayView<FDAInventorySlot> SavedSlots, const FDAItemCatalog& Catalog)
{
	FDAInventory Restored = Inventory;
	for (FDAInventorySlot& Slot : Restored.Slots)
	{
		Slot.Clear();
	}
	// Overflow is re-added below with the weight limit off; the real limit is put back at the end.
	Restored.MaxWeight = 0.f;

	// Overflow in first-seen order, so the result does not depend on hash order.
	struct FOverflow
	{
		FName ItemId;
		int32 Wear = 0;
		int64 Count = 0;
		FDAItemProvenance Provenance;
	};
	TArray<FOverflow> Overflow;
	auto AddOverflow = [&Overflow](const FDAInventorySlot& Saved, int64 Count)
	{
		// A marked item is one of a kind and gets an entry of its own.
		FOverflow* Entry = Saved.HasProvenance() ? nullptr : Overflow.FindByPredicate([&Saved](const FOverflow& Candidate) { return Candidate.ItemId == Saved.ItemId && Candidate.Wear == Saved.Wear && !Candidate.Provenance.IsSet(); });
		if (!Entry)
		{
			Entry = &Overflow.Add_GetRef({Saved.ItemId, Saved.Wear, 0, Saved.Provenance});
		}
		Entry->Count += Count;
	};

	// Pass 1: saved slots that still exist go back to the same index. Nothing else writes to slot I before
	// saved slot I is handled, so the target is always empty here.
	const int32 InRange = FMath::Min(SavedSlots.Num(), Restored.NumSlots());
	for (int32 Index = 0; Index < InRange; ++Index)
	{
		const FDAInventorySlot& Saved = SavedSlots[Index];
		if (Saved.IsEmpty())
		{
			continue;
		}
		const UDAItemDefinition* Def = Catalog.FindItemDefinition(Saved.ItemId);
		if (!Def)
		{
			// The definition is gone (renamed or removed asset). Keep the slot exactly as saved.
			Restored.Slots[Index] = Saved;
			continue;
		}
		const int32 InPlace = FMath::Min(Saved.Count, FMath::Max(1, Def->MaxStack));
		Restored.Slots[Index] = FDAInventorySlot(Saved.ItemId, InPlace, Saved.Wear);
		if (Saved.Count == 1 && FDAItemProvenanceRules::CanCarryProvenance(*Def))
		{
			Restored.Slots[Index].Provenance = Saved.Provenance;
		}
		if (Saved.Count > InPlace)
		{
			AddOverflow(Saved, Saved.Count - InPlace);
		}
	}

	// Pass 2: saved slots beyond the current slot count. Unknown items can't go through the stacking rules, so
	// they take the first empty slot as they are; known items join the overflow.
	for (int32 Index = InRange; Index < SavedSlots.Num(); ++Index)
	{
		const FDAInventorySlot& Saved = SavedSlots[Index];
		if (Saved.IsEmpty())
		{
			continue;
		}
		if (Catalog.FindItemDefinition(Saved.ItemId))
		{
			AddOverflow(Saved, Saved.Count);
			continue;
		}
		FDAInventorySlot* Target = Restored.Slots.FindByPredicate([](const FDAInventorySlot& Slot) { return Slot.IsEmpty(); });
		if (!Target)
		{
			return EDAInventoryResult::NotEnoughSpace;
		}
		*Target = Saved;
	}

	for (const FOverflow& Entry : Overflow)
	{
		int64 Left = Entry.Count;
		while (Left > 0)
		{
			const int32 Chunk = static_cast<int32>(FMath::Min<int64>(Left, FDAInventory::MaxRequestCount));
			FDAInventorySlot Stack(Entry.ItemId, Chunk, Entry.Wear);
			Stack.Provenance = Entry.Provenance;
			const EDAInventoryResult Result = Restored.AddStack(Catalog, Stack);
			if (Result != EDAInventoryResult::Success)
			{
				return EDAInventoryResult::NotEnoughSpace;
			}
			Left -= Chunk;
		}
	}

	Restored.MaxWeight = Inventory.MaxWeight;
	Inventory = MoveTemp(Restored);
	return EDAInventoryResult::Success;
}

bool FDAPersistenceRules::ValidatePlayerRecord(const FDAPlayerSaveRecord& Record, const FString& ExpectedKey, FString* OutError)
{
	auto Fail = [OutError](const FString& Message)
	{
		if (OutError)
		{
			*OutError = Message;
		}
		return false;
	};

	if (!Record.PlayerKey.Equals(ExpectedKey, ESearchCase::CaseSensitive))
	{
		return Fail(FString::Printf(TEXT("record belongs to '%s', expected '%s'"), *Record.PlayerKey, *ExpectedKey));
	}
	if (Record.Coins < 0 || Record.Coins > FDACoinPurse::MaxCoins)
	{
		return Fail(FString::Printf(TEXT("coin %lld is out of range"), Record.Coins));
	}
	if (Record.Slots.Num() > FDAInventory::MaxSlotCount)
	{
		return Fail(TEXT("too many slots"));
	}
	for (const FDAInventorySlot& Slot : Record.Slots)
	{
		const bool bEmpty = Slot.ItemId.IsNone() && Slot.Count == 0;
		const bool bFilled = !Slot.ItemId.IsNone() && Slot.Count > 0 && Slot.Count <= FDAInventory::MaxRequestCount;
		if ((!bEmpty && !bFilled) || Slot.Wear < 0)
		{
			return Fail(TEXT("a slot is malformed"));
		}
	}
	TSet<FName> SectionIds;
	for (const FDASaveSection& Section : Record.Sections)
	{
		bool bDuplicate = false;
		SectionIds.Add(Section.Id, &bDuplicate);
		if (Section.Id.IsNone() || bDuplicate)
		{
			return Fail(TEXT("a section is unnamed or repeated"));
		}
	}
	return true;
}
