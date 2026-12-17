// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Guilds/DAGuildRoster.h"
#include "Territory/DATerritoryMap.h"

/**
 * Saves and loads the guild roster and the territory map as one world section ("DAGuilds").
 *
 * Plain data in, plain data out: no world or actor. The territory definitions (costs, zone tier, objective count)
 * are NOT saved; they come from the placed volumes on every start. Only what players changed is kept: guilds,
 * members, treasuries, invites, join cooldowns, who owns each territory with its timers, and open sieges.
 *
 * Reading checks everything before it touches the live data: ids, ranks, sizes, one guild per player, a leader
 * in every guild, no negative coin, and that every owner and siege points at a real guild. A section that fails
 * any check is refused whole and the server keeps what it has (the persistence layer then carries the original
 * bytes forward untouched, so nothing is lost while someone fixes it).
 */
namespace DAGuildPersistence
{
	/** World section id and layout version. Bump the version and add a migration when the layout changes. */
	inline const FName SectionId = TEXT("DAGuilds");
	constexpr uint32 SectionVersion = 1;

	/** Longest list or name accepted when reading, so a damaged count can't cause a huge allocation. */
	constexpr int32 MaxGuilds = 100000;

	/** Writes Roster and the player-made state of Map. Deterministic: the same data always gives the same bytes. */
	DAGAMEPLAY_API void Write(const FDAGuildRoster& Roster, const FDATerritoryMap& Map, TArray<uint8>& OutData);

	/**
	 * Reads a section. On success OutRoster and OutMap hold the saved state (OutMap's territories carry saved state
	 * only; RegisterTerritory later fills in each definition and keeps that state). On failure they are untouched
	 * and OutError says why.
	 */
	DAGAMEPLAY_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAGuildRoster& OutRoster, FDATerritoryMap& OutMap, FString& OutError);
}
