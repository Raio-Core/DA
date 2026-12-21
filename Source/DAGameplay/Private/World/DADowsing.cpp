// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DADowsing.h"
#include "Dice/DADiceSubsystem.h"
#include "Math/RandomStream.h"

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
		Reading.CompassHint = TEXT("No Signal");
		return Reading;
	}

	Reading.bInRange = true;
	Reading.SignalStrength = FMath::Clamp(1.0f - (Dist2D / MaxRangeCm), 0.f, 1.0f);

	if (Dist2D <= 300.f)
	{
		Reading.CompassHint = TEXT("Underfoot");
		return Reading;
	}

	// UE world axes: +X North, +Y East (clockwise 0..360 from +X).
	const float AngleDeg = FMath::Fmod(FMath::RadiansToDegrees(FMath::Atan2(Delta.Y, Delta.X)) + 360.f, 360.f);
	static const TCHAR* Directions[8] = {
		TEXT("North"), TEXT("North-East"), TEXT("East"), TEXT("South-East"),
		TEXT("South"), TEXT("South-West"), TEXT("West"), TEXT("North-West")
	};
	const int32 Sector = FMath::RoundToInt(AngleDeg / 45.f) % 8;
	Reading.CompassHint = Directions[Sector];
	return Reading;
}

bool FDADowsingLogic::CanSenseTarget(const int32 SkillModifier, const float DistanceCm, const float MaxRangeCm, FRandomStream& Stream)
{
	if (MaxRangeCm <= 0.f || DistanceCm > MaxRangeCm)
	{
		return false;
	}
	// Closer targets are much easier to dowse (DC 8 underfoot up to DC 18 at edge of range).
	const float Ratio = FMath::Clamp(DistanceCm / MaxRangeCm, 0.f, 1.0f);
	const int32 DC = FMath::RoundToInt(8.f + Ratio * 10.f);
	const FDADiceRollResult Roll = UDADiceSubsystem::RollD20(
		SkillModifier, DC, EDADiceRollMode::Normal, TEXT("DowsingRod"), &Stream);
	return Roll.bSuccess;
}
