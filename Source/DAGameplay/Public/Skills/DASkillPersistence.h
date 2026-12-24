// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Skills/DASkillTypes.h"

/**
 * The player section "DASkills" in the server checkpoint (see UDAPersistenceSubsystem::RegisterPlayerSection).
 *
 * Layout, version 2 (FDASaveWriter, little-endian):
 *   u32 count, then per skill: name SkillId, i64 Xp, u8 Lock, i64 LastUsedAt (Unix seconds, 0 = unknown).
 * Version 1 had no LastUsedAt. It still loads: those skills start their rust clock at login, so nobody loses levels
 * for time that was never recorded.
 * Levels are not stored: they are recomputed from experience on load, so a retuned curve applies to everyone.
 */
namespace DASkillPersistence
{
	inline const FName PlayerSectionId = FName(TEXT("DASkills"));
	constexpr uint32 SectionVersion = 2;

	/** Most skills one record may hold; anything bigger is damaged data. */
	constexpr int32 MaxSkills = 1024;

	DAGAMEPLAY_API void Write(const FDASkillSet& Set, TArray<uint8>& OutData);

	/** False (with a reason, and OutSet untouched) for an unknown version, damaged bytes, bad values or duplicates. */
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDASkillSet& OutSet, FString& OutError);
}
