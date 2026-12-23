// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAStructureLedger.h"

/**
 * Saves every structure, its pieces included, as one world section ("DAStructures") in the server's world checkpoint.
 * Plain data in and out. Reading checks every value before anything is applied, and a bad section changes nothing.
 * Limits in Project Settings are not checked here: lowering one must never make an existing world unreadable.
 */
namespace DAStructurePersistence
{
	inline const FName SectionId = TEXT("DAStructures");
	constexpr uint32 SectionVersion = 2;

	/** Refuse sections claiming more than this. */
	constexpr int32 MaxStructures = 200000;
	constexpr int32 MaxPartsPerStructure = 20000;

	DABUILDING_API void Write(const FDAStructureLedger& Ledger, TArray<uint8>& OutData);

	DABUILDING_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDAStructureRecord>& OutRecords, int64& OutNextId, FString& OutError,
		int64* OutUpkeepClock = nullptr);
}
