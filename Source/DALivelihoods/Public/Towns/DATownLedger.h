// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Towns/DATownTypes.h"

/**
 * Every settlement's lasting record, as plain C++: who was founded, what the daily counts found, how each town is doing.
 * No UObject, actor or world. UDATownSubsystem owns one and feeds it a count a day on the server.
 *
 * It only reads the simulation's numbers. Nothing here creates, moves or destroys people, coin or goods; the town's store is
 * kept here, and changed by whoever gathers for it or builds from it.
 * Determinism: towns are kept in name order and there is no randomness, so the same counts give the same ledger.
 */
class DALIVELIHOODS_API FDATownLedger
{
public:
	/** Adds a town, or updates the land and faction of a known one and keeps its history. Refused without a region. */
	bool Register(FName TownRegion, FName FactionId, const FDATownLand& Land);

	/** Records that People settled here. Founding a town again (after it emptied) starts its history afresh. */
	bool MarkFounded(FName TownRegion, int32 People);

	bool IsFounded(FName TownRegion) const;

	/**
	 * Takes one day's count into a town's averages and judges its mood. Day is CountDayAt for the count; the day of the
	 * last count is refused, as is a negative one. Days missed in between are not made up. Counting anyone marks the town founded, so worlds
	 * saved before the ledger existed pick up their towns on the first count.
	 */
	bool ApplyCount(FName TownRegion, int64 Day, double SimSeconds, const FDATownCensus& Census, const FDATownRules& Rules);

	/** Replaces a town's store. Amounts of zero or less are dropped. */
	bool SetStore(FName TownRegion, const TMap<FName, int32>& Store);

	const FDATownState* Find(FName TownRegion) const;
	const TArray<FDATownState>& GetTowns() const { return Towns; }

	/** Takes saved towns. A town already registered keeps its land and faction; the rest wait for their settlement. */
	void RestoreSaved(TArray<FDATownState>&& Saved);

	static EDATownMood Judge(const FDATownCensus& Census, const FDATownAverages& Averages, const FDATownRules& Rules);

	/** World day of the most recent CountHour at or before CalendarSeconds. Changes once a day, at that hour. */
	static int64 CountDayAt(double CalendarSeconds, float CountHour);

private:
	FDATownState* FindMutable(FName TownRegion);
	void Sort();

	TArray<FDATownState> Towns;
};
