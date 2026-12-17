// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/** What is saved of the world clock: where the calendar and the sky's day are. */
struct DASIMULATION_API FDAWorldClockSave
{
	/** World seconds since the world began (the economy clock: sets date, season, moon phase and weather). */
	double WorldSeconds = 0.0;

	/** How far through the sky's own day it is, 0 up to (not including) 1. */
	double SkyDayFraction = 0.0;
};

/**
 * Saves the world clock as one world section ("DAWorldClock") in the server's world checkpoint, so a restart
 * continues from the same date and time of day. Plain data in and out, no world or actor.
 *
 * Weather needs nothing of its own: it is a pure function of the seed and world seconds, so restoring the
 * clock restores the weather. Reading checks the values before anything is applied.
 */
namespace DAWorldClockPersistence
{
	/** World section id and layout version. Bump the version and add a migration when the layout changes. */
	inline const FName SectionId = TEXT("DAWorldClock");
	constexpr uint32 SectionVersion = 1;

	/** Writes Clock. Deterministic: the same values always give the same bytes. */
	DASIMULATION_API void Write(const FDAWorldClockSave& Clock, TArray<uint8>& OutData);

	/** Reads a section. On failure OutClock is untouched and OutError says why. */
	DASIMULATION_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, FDAWorldClockSave& OutClock, FString& OutError);
}
