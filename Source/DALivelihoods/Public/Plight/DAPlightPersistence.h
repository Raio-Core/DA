// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Plight/DAPlight.h"

/**
 * Saves village plight (every settlement's troubles, standing, stories on the road, open pleas, who was where, fair prices)
 * as one world section ("DAVillagePlight"). Plain data in and out. Reading checks every value first, and a section that
 * fails any check is refused whole, so the server keeps what it has.
 */
namespace DAPlightPersistence
{
	inline const FName SectionId = TEXT("DAVillagePlight");
	constexpr uint32 SectionVersion = 1;

	constexpr int32 MaxSettlements = 20000;
	constexpr int32 MaxPlayers = 200000;
	constexpr int32 MaxEntriesPerPlayer = 20000;
	constexpr int32 MaxStories = 100000;
	constexpr int32 MaxPleas = 200000;
	constexpr int32 MaxPresence = 400000;
	constexpr int32 MaxPrices = 400000;
	constexpr int32 MaxListed = 20000;

	/** Writes sorted (regions, players and keys in name order), so the same state gives the same bytes. */
	DALIVELIHOODS_API void Write(const FDAPlightSaveState& State, TArray<uint8>& OutData);

	/** Replaces Out only when the whole section reads cleanly. */
	DALIVELIHOODS_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAPlightSaveState& Out, FString& OutError);
}
