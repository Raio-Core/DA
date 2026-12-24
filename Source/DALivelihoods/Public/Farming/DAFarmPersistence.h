// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Farming/DAFarmTypes.h"

/**
 * Saves every plot and pen (crops, growth, care, animals, feed and waiting produce) as one world section ("DAFarms") in
 * the server's world checkpoint, next to the NPCs it belongs with. Plain data in and out. Reading checks every value
 * before anything is applied, and a bad section changes nothing.
 */
namespace DAFarmPersistence
{
	inline const FName SectionId = TEXT("DAFarms");
	/** 2 added each working's richness and the workers' skills and tool condition. Version 1 sections still load. */
	constexpr uint32 SectionVersion = 2;

	/** Refuse sections claiming more than this many sites or animals per pen. */
	constexpr int32 MaxSites = 20000;
	constexpr int32 MaxAnimalsPerPen = 512;
	constexpr int32 MaxWorkers = 200000;
	constexpr int32 MaxValuesPerWorker = 64;

	DALIVELIHOODS_API void Write(const TArray<FDAFarmPlot>& Plots, const TArray<FDAAnimalPen>& Pens, const TArray<FDAFarmWorker>& Workers, TArray<uint8>& OutData);
	DALIVELIHOODS_API void Write(const TArray<FDAFarmPlot>& Plots, const TArray<FDAAnimalPen>& Pens, TArray<uint8>& OutData);

	DALIVELIHOODS_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDAFarmPlot>& OutPlots, TArray<FDAAnimalPen>& OutPens,
		TArray<FDAFarmWorker>& OutWorkers, FString& OutError);
	DALIVELIHOODS_API bool Read(uint32 SavedVersion, const TArray<uint8>& Data, TArray<FDAFarmPlot>& OutPlots, TArray<FDAAnimalPen>& OutPens, FString& OutError);
}
