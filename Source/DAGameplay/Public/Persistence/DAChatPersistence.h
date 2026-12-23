// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Chat/DAChatTypes.h"

/**
 * Saves and loads chat ignore lists as one world section ("DAChat"), so /ignore survives a server restart.
 *
 * Plain data in, plain data out: no world or actor. Moderator mutes are not saved here; the admin suite keeps them
 * in its own moderation file and pushes them to chat when a muted player logs in.
 *
 * Reading checks every owner and entry before anything is replaced. A damaged section is refused whole and the
 * server keeps what it has (the persistence layer carries the original bytes forward untouched).
 */
namespace DAChatPersistence
{
	/** World section id and layout version. Bump the version and add a migration when the layout changes. */
	inline const FName SectionId = TEXT("DAChat");
	constexpr uint32 SectionVersion = 1;

	/** Most owners accepted when reading, so a damaged count can't cause a huge allocation. */
	constexpr int32 MaxOwners = 1000000;
	/** Most entries accepted on one list when reading. Lists over the live cap are cut when they are applied. */
	constexpr int32 MaxEntriesPerOwner = 10000;

	/** Writes every non-empty list. Deterministic: owners and entries come out in a fixed order. */
	DAGAMEPLAY_API void Write(const TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>>& Ignores, TArray<uint8>& OutData);

	/** Reads a section. On success OutIgnores holds the saved lists; on failure it is untouched and OutError says why. */
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, TMap<FDAPlayerKey, TArray<FDAChatIgnoreEntry>>& OutIgnores, FString& OutError);
}
