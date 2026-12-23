// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Discovery/DADiscoveryLogic.h"

/**
 * What exploring keeps in the server checkpoint (see UDAPersistenceSubsystem).
 *
 * Player section "DADiscoveries", version 1: u32 count, then per place: name Id, u8 state bits;
 *   u32 count, then per rewarded collection: name Id.
 * World section "DAFirstFinders", version 1: u32 count, then per place: name Id, string player name.
 */
namespace DADiscoveryPersistence
{
	inline const FName PlayerSectionId = FName(TEXT("DADiscoveries"));
	inline const FName WorldSectionId = FName(TEXT("DAFirstFinders"));
	constexpr uint32 SectionVersion = 1;

	/** More than this in one list is damaged data. */
	constexpr int32 MaxEntries = 4096;
	constexpr int32 MaxNameLength = 64;

	DAEXPLORATION_API void WriteRecord(const FDADiscoveryRecord& Record, TArray<uint8>& OutData);
	/** False (with a reason, and OutRecord untouched) for another version, damaged bytes, bad values or duplicates. */
	DAEXPLORATION_API bool ReadRecord(uint32 SavedVersion, const TArray<uint8>& Data, FDADiscoveryRecord& OutRecord, FString& OutError);

	DAEXPLORATION_API void WriteFirsts(const TMap<FName, FString>& Firsts, TArray<uint8>& OutData);
	DAEXPLORATION_API bool ReadFirsts(uint32 SavedVersion, const TArray<uint8>& Data, TMap<FName, FString>& OutFirsts, FString& OutError);
}
