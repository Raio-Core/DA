// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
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
	constexpr uint32 SectionVersion = 1;

	/** Refuse sections claiming more than this many works, lines per work or names per board. */
	constexpr int32 MaxWorks = 20000;
	constexpr int32 MaxLines = 64;
	constexpr int32 MaxCredits = 64;

	DALIVELIHOODS_API void Write(const TArray<FDAPublicWorkState>& States, const FDAPublicWorksTotals& Totals, int64 LastRegionDay, TArray<uint8>& OutData);

	DALIVELIHOODS_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDAPublicWorkState>& OutStates, FDAPublicWorksTotals& OutTotals,
		int64& OutLastRegionDay, FString& OutError);
}
