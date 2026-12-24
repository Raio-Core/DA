// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Towns/DATownTypes.h"

/**
 * Saves the town ledger as one world section ("DATowns") in the server's world checkpoint. The last count's details and
 * the land are not saved: the next count and the placed settlement supply them. Reading checks every value before
 * anything is applied, and a bad section changes nothing.
 */
namespace DATownPersistence
{
	inline const FName SectionId = TEXT("DATowns");
	/** 2 adds the town's store. Version 1 still loads, with empty stores. */
	constexpr uint32 SectionVersion = 2;

	/** Refuse sections claiming more than this many towns. */
	constexpr int32 MaxTowns = 20000;

	/** Refuse a store with more kinds of item than this. */
	constexpr int32 MaxStoreItems = 1000;

	DALIVELIHOODS_API void Write(const TArray<FDATownState>& Towns, TArray<uint8>& OutData);

	DALIVELIHOODS_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDATownState>& OutTowns, FString& OutError);
}
