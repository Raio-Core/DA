// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "PublicWorks/DAPublicWorksSabotage.h"
#include "PublicWorks/DAPublicWorksTypes.h"

/**
 * Saves every public work's state (integrity, open repair round with what was given, honour boards, wear clock) and
 * the conservation totals as one world section ("DAPublicWorks"). Definitions are not saved: they come from the placed
 * sites on every start. Plain data in and out.
 *
 * Reading checks every value first (sizes, ranges, pledged never above needed, totals that add up) and a section that
 * fails any check is refused whole, so the server keeps what it has and the persistence layer carries the bytes forward.
 */
namespace DAPublicWorksPersistence
{
	inline const FName SectionId = TEXT("DAPublicWorks");
	/** 2 adds what thieves carried off (sabotage). Version 1 sections still load, with nothing carried off. */
	constexpr uint32 SectionVersion = 2;

	/** Refuse sections claiming more than this many works, lines per work or names per board. */
	constexpr int32 MaxWorks = 20000;
	constexpr int32 MaxLines = 64;
	constexpr int32 MaxCredits = 64;

	DALIVELIHOODS_API void Write(const TArray<FDAPublicWorkState>& States, const FDAPublicWorksTotals& Totals, int64 LastRegionDay, TArray<uint8>& OutData);

	DALIVELIHOODS_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDAPublicWorkState>& OutStates, FDAPublicWorksTotals& OutTotals,
		int64& OutLastRegionDay, FString& OutError);
}

/**
 * Saves what sabotage left behind (jams, poison, hidden weakening, how upset villages are, who the law knows) as its own
 * world section ("DAPublicWorksSabotage"), beside the works themselves. Refused whole on any bad value, like the works.
 */
namespace DAPublicWorksSabotagePersistence
{
	inline const FName SectionId = TEXT("DAPublicWorksSabotage");
	constexpr uint32 SectionVersion = 1;

	constexpr int32 MaxEntries = 100000;

	DALIVELIHOODS_API void Write(const FDAPublicWorksSabotage& Sabotage, TArray<uint8>& OutData);

	/** Replaces Out's contents only when the whole section reads cleanly. */
	DALIVELIHOODS_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAPublicWorksSabotage& Out, FString& OutError);
}
