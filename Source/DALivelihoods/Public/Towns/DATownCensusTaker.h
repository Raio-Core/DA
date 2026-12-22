// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Towns/DATownTypes.h"

class FDAFarmSimulation;
class FDANpcArchetypeSource;
class FDANpcSimulation;

/** Counts every settlement's people, goods and fields from the live records. Reads only; changes nothing. */
struct DALIVELIHOODS_API FDATownCensusTaker
{
	/**
	 * One pass over all people, plots and pens, so the cost does not grow with the number of towns. Deaths are those after
	 * SinceSimSeconds, looked up per region. Regions with neither people, recent deaths nor farms are absent. Farms may be null.
	 */
	static TMap<FName, FDATownCensus> CountAll(const FDANpcSimulation& Npcs, const FDANpcArchetypeSource& Archetypes, const FDAFarmSimulation* Farms,
		TFunctionRef<double(FName /*Region*/)> SinceSimSeconds, const FDATownRules& Rules);
};
