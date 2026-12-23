// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADowsing.generated.h"

struct FDADiceRollResult;
struct FDAWorldDiceRules;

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

	/** 8-way compass bearing ("north-east"), or "underfoot". Empty out of range. */
	UPROPERTY(BlueprintReadOnly, Category = "World|Dowsing")
	FText CompassHint;
};

/** Pure dowsing rules. The dice are rolled by the caller (UDAInteractionComponent::RequestDowse). */
struct DAGAMEPLAY_API FDADowsingLogic
{
	static FDADowsingReading EvaluateBearing(const FVector& SearcherPos, const FVector& TargetPos, float MaxRangeCm);

	/** What a d20 must reach to feel something this far away. */
	static int32 DifficultyAt(float DistanceCm, const FDAWorldDiceRules& Rules);

	/** What one roll feels among Targets, nearest first, at most Rules.DowsingMaxFinds. A natural 1 feels nothing. */
	static TArray<FDADowsingReading> Sweep(const FVector& SearcherPos, TConstArrayView<FVector> Targets, const FDADiceRollResult& Roll, const FDAWorldDiceRules& Rules);

	/** "north-east, strongly". */
	static FText Describe(const FDADowsingReading& Reading);
};
