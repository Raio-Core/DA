// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADowsing.generated.h"

/** Result of a dowsing-rod sweep toward a buried bell or barrow stash. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDADowsingReading
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "World|Dowsing")
	bool bInRange = false;

	UPROPERTY(BlueprintReadOnly, Category = "World|Dowsing")
	float DistanceCm = 0.f;

	/** Normalized pulse intensity [0..1], strongest right over the target. */
	UPROPERTY(BlueprintReadOnly, Category = "World|Dowsing")
	float SignalStrength = 0.f;

	/** 8-way compass bearing hint (e.g. "North-East", "Here"). */
	UPROPERTY(BlueprintReadOnly, Category = "World|Dowsing")
	FString CompassHint;
};

/** Pure deterministic dowsing-rod bearing and d20 sense helper. */
struct DAGAMEPLAY_API FDADowsingLogic
{
	static FDADowsingReading EvaluateBearing(const FVector& SearcherPos, const FVector& TargetPos, float MaxRangeCm);
	static bool CanSenseTarget(int32 SkillModifier, float DistanceCm, float MaxRangeCm, FRandomStream& Stream);
};
