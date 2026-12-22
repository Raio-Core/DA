// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DADowsing.h"
#include "Dice/DADndWorldInteractions.h"

#define LOCTEXT_NAMESPACE "DADowsing"

FDADowsingReading FDADowsingLogic::EvaluateBearing(const FVector& SearcherPos, const FVector& TargetPos, const float MaxRangeCm)
{
	FDADowsingReading Reading;
	if (MaxRangeCm <= 0.f)
	{
		return Reading;
	}

	const FVector Delta = TargetPos - SearcherPos;
	const float Dist2D = FVector2D(Delta.X, Delta.Y).Size();
	Reading.DistanceCm = Dist2D;
	if (Dist2D > MaxRangeCm)
	{
		return Reading;
	}

	Reading.bInRange = true;
	Reading.SignalStrength = FMath::Clamp(1.0f - (Dist2D / MaxRangeCm), 0.f, 1.0f);

	if (Dist2D <= 300.f)
	{
		Reading.CompassHint = LOCTEXT("Underfoot", "underfoot");
		return Reading;
	}

	// UE world axes: +X North, +Y East (clockwise 0..360 from +X).
	const float AngleDeg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)) + 360.f, 360.f);
	const FText Directions[8] = {
		LOCTEXT("N", "north"), LOCTEXT("NE", "north-east"), LOCTEXT("E", "east"), LOCTEXT("SE", "south-east"),
		LOCTEXT("S", "south"), LOCTEXT("SW", "south-west"), LOCTEXT("W", "west"), LOCTEXT("NW", "north-west")
	};
	const int32 Sector = FMath::RoundToInt(AngleDeg / 45.f) % 8;
	Reading.CompassHint = Directions[Sector];
	return Reading;
}

int32 FDADowsingLogic::DifficultyAt(float DistanceCm, const FDAWorldDiceRules& Rules)
{
	const float Ratio = FMath::Clamp(DistanceCm / FMath::Max(1.f, Rules.DowsingRangeCm), 0.f, 1.f);
	return FMath::RoundToInt32(FMath::Lerp(static_cast<float>(Rules.DowsingNearDC), static_cast<float>(Rules.DowsingFarDC), Ratio));
}

TArray<FDADowsingReading> FDADowsingLogic::Sweep(const FVector& SearcherPos, TConstArrayView<FVector> Targets, const FDADiceRollResult& Roll, const FDAWorldDiceRules& Rules)
{
	TArray<FDADowsingReading> Felt;
	if (Roll.bCriticalFailure)
	{
		return Felt;
	}
	for (const FVector& Target : Targets)
	{
		const FDADowsingReading Reading = EvaluateBearing(SearcherPos, Target, Rules.DowsingRangeCm);
		if (Reading.bInRange && (Roll.bCriticalSuccess || Roll.Total >= DifficultyAt(Reading.DistanceCm, Rules)))
		{
			Felt.Add(Reading);
		}
	}
	Felt.Sort([](const FDADowsingReading& A, const FDADowsingReading& B) { return A.DistanceCm < B.DistanceCm; });
	Felt.SetNum(FMath::Min(Felt.Num(), FMath::Max(1, Rules.DowsingMaxFinds)));
	return Felt;
}

FText FDADowsingLogic::Describe(const FDADowsingReading& Reading)
{
	const FText Strength = Reading.SignalStrength > 0.75f ? LOCTEXT("Strong", "strongly")
		: Reading.SignalStrength > 0.4f ? LOCTEXT("Steady", "steadily") : LOCTEXT("Faint", "faintly");
	return FText::Format(LOCTEXT("Pull", "{0}, {1}"), Reading.CompassHint, Strength);
}

#undef LOCTEXT_NAMESPACE
