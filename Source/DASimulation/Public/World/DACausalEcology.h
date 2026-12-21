// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DACausalEcology.generated.h"

/**
 * Ecological state for one region of the Sundered Reach.
 * All values are normalized [0..1] except PreyPopulation [0..2] (1.0 = healthy baseline).
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDARegionEcology
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ecology")
	FName RegionId;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ecology")
	float PreyPopulation = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ecology")
	float PredatorPressure = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ecology")
	float RootrotLoad = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ecology")
	float PendingSuckerRebound = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ecology")
	float AshFertility = 0.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ecology")
	float WellPurity = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Ecology")
	bool bSaltBarrierActive = false;
};

/**
 * Pure deterministic causal ecological ripple rules:
 * - Over-hunting deer/boar shifts starving wolves toward settlement raids.
 * - Burned Rootrot ash enriches rare herb yields, while partial burns sucker back.
 * - Fouled wells, high Rootrot, and wolf raids drive NPC migration pressure.
 */
struct DASIMULATION_API FDACausalEcologyLogic
{
	static void RecordPreyHunted(FDARegionEcology& State, float Amount);
	static void RecordRootrotSpread(FDARegionEcology& State, float Amount);
	static void RecordRootrotBurned(FDARegionEcology& State, float BurnAmount, bool bCompleteBurn);
	static void RecordWellFouled(FDARegionEcology& State, float Severity);
	static void RecordWellCleansed(FDARegionEcology& State, float Amount);
	static void StepDays(FDARegionEcology& State, float DaysElapsed);

	static float ComputeWolfRaidRisk(const FDARegionEcology& State);
	static float ComputeHerbYieldMultiplier(const FDARegionEcology& State);
	static float ComputeMigrationPressure(const FDARegionEcology& State);
};
