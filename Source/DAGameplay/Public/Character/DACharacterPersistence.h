// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Character/DACharacterTypes.h"

class FDACharacterNames;

/**
 * Characters in the server checkpoint (see UDAPersistenceSubsystem). Two sections:
 *
 *  - Player section "DACharacter", version 1: u32 x4 character ID, i64 created at (Unix seconds), string name,
 *    name homeland, u8 sex, u8 height percent, u32 count, then per choice: name slot, name option.
 *  - World section "DACharacterNames", version 1: u32 count, then per claim: string name key, string player key.
 *    Lets the server refuse a taken name while its owner is offline.
 *
 * Both hold IDs only, so either can move to an online database without touching the rest of the game.
 */
namespace DACharacterPersistence
{
	inline const FName PlayerSectionId = FName(TEXT("DACharacter"));
	inline const FName NamesSectionId = FName(TEXT("DACharacterNames"));
	constexpr uint32 SectionVersion = 1;

	DAGAMEPLAY_API void Write(const FDACharacterProfile& Profile, TArray<uint8>& OutData);

	/**
	 * False (with a reason, and OutProfile untouched) only for a newer version or damaged bytes, because a failed
	 * section keeps the player from trading. Homelands and options the data file no longer has are not an error.
	 */
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDACharacterProfile& OutProfile, FString& OutError);

	DAGAMEPLAY_API void WriteNames(const FDACharacterNames& Names, TArray<uint8>& OutData);
	DAGAMEPLAY_API bool ReadNames(uint32 SavedVersion, const TArray<uint8>& Data, FDACharacterNames& OutNames, FString& OutError);
}
