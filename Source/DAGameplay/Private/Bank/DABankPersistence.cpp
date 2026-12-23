// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Bank/DABankPersistence.h"
#include "Economy/DACoinPurse.h"
#include "Items/DAItemProvenancePersistence.h"
#include "Persistence/DAPersistenceRules.h"
#include "Persistence/DASaveCodec.h"

namespace DABankPersistencePrivate
{
	/** Slot index, name (at least its 4-byte length), count, wear, marked. */
	constexpr int32 MinEntryBytes = 4 + 4 + 4 + 4 + 1;
}

bool DABankPersistence::IsEmpty(const FDAInventory& Vault, int64 Coins)
{
	return Coins == 0 && !Vault.Slots.ContainsByPredicate([](const FDAInventorySlot& Slot) { return !Slot.IsEmpty(); });
}

void DABankPersistence::Write(const FDAInventory& Vault, int64 Coins, TArray<uint8>& OutData)
{
	int32 NumFilled = 0;
	for (const FDAInventorySlot& Slot : Vault.Slots)
	{
		NumFilled += Slot.IsEmpty() ? 0 : 1;
	}

	FDASaveWriter Writer;
	Writer.WriteI64(Coins);
	Writer.WriteU32(static_cast<uint32>(NumFilled));
	for (int32 Index = 0; Index < Vault.Slots.Num(); ++Index)
	{
		const FDAInventorySlot& Slot = Vault.Slots[Index];
		if (Slot.IsEmpty())
		{
			continue;
		}
		Writer.WriteI32(Index);
		Writer.WriteName(Slot.ItemId);
		Writer.WriteI32(Slot.Count);
		Writer.WriteI32(Slot.Wear);
		Writer.WriteBool(Slot.HasProvenance());
		if (Slot.HasProvenance())
		{
			DAItemProvenancePersistence::Write(Writer, Slot.Provenance);
		}
	}
	OutData = MoveTemp(Writer.GetBuffer());
}

bool DABankPersistence::Read(uint32 SavedVersion, const TArray<uint8>& Data, FDASavedBank& OutBank, FString& OutError)
{
	if (SavedVersion != SectionVersion)
	{
		OutError = FString::Printf(TEXT("bank section version %u is not %u"), SavedVersion, SectionVersion);
		return false;
	}

	FDASaveReader Reader(Data);
	FDASavedBank Loaded;
	int32 Count = 0;
	if (!Reader.ReadI64(Loaded.Coins) || Loaded.Coins < 0 || Loaded.Coins > FDACoinPurse::MaxCoins)
	{
		OutError = TEXT("bank: bad coin");
		return false;
	}
	if (!Reader.ReadCount(Count, DABankPersistencePrivate::MinEntryBytes) || Count > FDAInventory::MaxSlotCount)
	{
		OutError = TEXT("bank: bad count");
		return false;
	}
	for (int32 Entry = 0; Entry < Count; ++Entry)
	{
		int32 SlotIndex = INDEX_NONE;
		FDAInventorySlot Slot;
		bool bMarked = false;
		if (!Reader.ReadI32(SlotIndex) || !Reader.ReadName(Slot.ItemId) || !Reader.ReadI32(Slot.Count) || !Reader.ReadI32(Slot.Wear)
			|| !Reader.ReadBool(bMarked) || (bMarked && !DAItemProvenancePersistence::Read(Reader, Slot.Provenance)))
		{
			OutError = TEXT("bank: truncated or damaged");
			return false;
		}
		// Slots are written in rising order, so one that is not past the last is a repeat or damage.
		if (SlotIndex < Loaded.Slots.Num() || SlotIndex >= FDAInventory::MaxSlotCount || Slot.ItemId.IsNone() || Slot.Count <= 0
			|| Slot.Count > FDAInventory::MaxRequestCount || Slot.Wear < 0 || (bMarked && Slot.Count != 1))
		{
			OutError = FString::Printf(TEXT("bank: bad entry %d"), Entry);
			return false;
		}
		Loaded.Slots.SetNum(SlotIndex + 1);
		Loaded.Slots[SlotIndex] = MoveTemp(Slot);
	}
	if (!Reader.IsAtEnd())
	{
		OutError = TEXT("bank: trailing bytes");
		return false;
	}
	OutBank = MoveTemp(Loaded);
	return true;
}

bool DABankPersistence::Restore(const FDASavedBank& Saved, const FDAItemCatalog& Catalog, FDAInventory& Vault, int64& Coins, FString& OutError)
{
	if (Saved.Coins < 0 || Saved.Coins > FDACoinPurse::MaxCoins)
	{
		OutError = TEXT("bank: coin out of range");
		return false;
	}
	const EDAInventoryResult Result = FDAPersistenceRules::RestoreInventory(Vault, Saved.Slots, Catalog);
	if (Result != EDAInventoryResult::Success)
	{
		OutError = FString::Printf(TEXT("bank: the saved items don't fit the vault (%d)"), static_cast<int32>(Result));
		return false;
	}
	Coins = Saved.Coins;
	return true;
}
