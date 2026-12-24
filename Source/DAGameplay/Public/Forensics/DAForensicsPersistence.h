// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Forensics/DAForensicsTypes.h"

/**
 * Saves and loads the death-site ledger as one world section ("DADeathSites"). Plain data, no world or actor.
 *
 * Times are written as ages (how long ago, how long left) against WorldNow, and read back against the new WorldNow,
 * so a restart or a clock change keeps every site exactly as old as it was. Sites that have run out are not written.
 * Remains never outlive a restart (loot containers are not saved), so every loaded player site reads as remains gone.
 * Reading checks every value; a damaged section is refused whole and the live ledger is left alone.
 */
namespace DAForensicsPersistence
{
	inline const FName SectionId = TEXT("DADeathSites");
	constexpr uint32 SectionVersion = 1;

	/** Longest list and label accepted when reading. */
	constexpr int32 MaxSavedRecords = 100000;
	constexpr int32 MaxLabelChars = 256;

	DAGAMEPLAY_API void Write(const FDADeathSiteLedger& Ledger, double WorldNow, TArray<uint8>& OutData);

	/** On success OutRecords and OutNextId hold the saved sites, with times rebuilt against WorldNow. */
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, double WorldNow, TArray<FDADeathRecord>& OutRecords,
		int64& OutNextId, FString& OutError);
}
