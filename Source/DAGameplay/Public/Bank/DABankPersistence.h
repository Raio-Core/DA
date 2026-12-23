// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Items/DAInventory.h"

class FDAItemCatalog;

/** One player's town bank as saved. */
struct FDASavedBank
{
	/** By slot index. Shorter than the vault when its last slots are empty. */
	TArray<FDAInventorySlot> Slots;
	int64 Coins = 0;
};

/**
 * The player section "DATownBank" in the server checkpoint: what a player keeps in the town bank. It is written in the
 * same record as their bags and purse, so an item or coin moving between them is never saved in both or in neither.
 *
 * Layout, version 1 (FDASaveWriter, little-endian):
 *   i64 coins, u32 count, then per filled slot in rising order: i32 slot index, name ItemId, i32 Count, i32 Wear,
 *   bool marked, and if so its maker's mark (DAItemProvenancePersistence).
 * Anything else an item comes to carry goes at the end of each entry as version 2. Read must go on taking version 1.
 */
namespace DABankPersistence
{
	inline const FName PlayerSectionId = FName(TEXT("DATownBank"));
	constexpr uint32 SectionVersion = 1;

	/** True when there is nothing to save. A player without the section has an empty bank. */
	DAGAMEPLAY_API bool IsEmpty(const FDAInventory& Vault, int64 Coins);

	DAGAMEPLAY_API void Write(const FDAInventory& Vault, int64 Coins, TArray<uint8>& OutData);

	/** False (with a reason, and OutBank untouched) for an unknown version, damaged bytes, bad values or a repeated slot. */
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDASavedBank& OutBank, FString& OutError);

	/**
	 * Replaces what Vault and Coins hold with Saved, by the same rules as the bags (FDAPersistenceRules::RestoreInventory):
	 * nothing is dropped for a changed stack size or an item whose definition is gone. If it can't all fit in the vault,
	 * this fails and changes nothing.
	 */
	DAGAMEPLAY_API bool Restore(const FDASavedBank& Saved, const FDAItemCatalog& Catalog, FDAInventory& Vault, int64& Coins, FString& OutError);
}
