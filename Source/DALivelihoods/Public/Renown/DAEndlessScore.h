// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAEndlessScore.generated.h"

/**
 * How a score that starts at 0 and runs both ways (renown, morality) grows without ever stopping. Up to FullGainUpTo
 * every point counts in full. Past it, on either side, each further point counts for less, but never for nothing. Points
 * that bring the score back towards 0 always count in full: a great name is slow to build and quick to lose, and a
 * terrible one can be mended.
 */
USTRUCT(BlueprintType)
struct DALIVELIHOODS_API FDAEndlessScoreCurve
{
	GENERATED_BODY()

	/** Points count in full until the score is this far from 0, either way. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve", meta = (ClampMin = "0.0"))
	float FullGainUpTo = 100.f;

	/** This far past FullGainUpTo a point counts for half, twice as far for a third, and so on. Higher = gains shrink more slowly. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Curve", meta = (ClampMin = "1.0"))
	float HalfGainAfter = 100.f;

	/**
	 * Score after Delta points. One big gain and the same gain in small steps end in the same place. Returns Score
	 * unchanged if Delta is 0 or not a number.
	 */
	float Apply(float Score, float Delta) const;
};
