// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Skills/DASkillTypes.h"

/**
 * The player section "DASkills" in the server checkpoint (see UDAPersistenceSubsystem::RegisterPlayerSection).
 *
 * Layout, version 1 (FDASaveWriter, little-endian):
 *   u32 count, then per skill: name SkillId, i64 Xp, u8 Lock.
 * Levels are not stored: they are recomputed from experience on load, so a retuned curve applies to everyone.
 */
namespace DASkillPersistence
{
	inline const FName PlayerSectionId = FName(TEXT("DASkills"));
	constexpr uint32 SectionVersion = 1;

	/** Most skills one record may hold; anything bigger is damaged data. */
	constexpr int32 MaxSkills = 1024;

	DAGAMEPLAY_API void Write(const FDASkillSet& Set, TArray<uint8>& OutData);

	/** False (with a reason, and OutSet untouched) for a newer version, damaged bytes, bad values or duplicates. */
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDASkillSet& OutSet, FString& OutError);
}
