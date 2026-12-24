// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Performance/DAPerformanceSettings.h"

#include "HAL/IConsoleManager.h"

namespace DAPerformancePrivate
{
	static void HandleEnabledChanged(IConsoleVariable*)
	{
		FDAPerformanceRules::OnEnabledChanged().Broadcast();
	}

	static TAutoConsoleVariable<bool> CVarEnabled(
		TEXT("da.Perf.Enabled"), true,
		TEXT("0 turns off everything in Project Settings > DarkAge Performance, to compare frame times with and without it."),
		FConsoleVariableDelegate::CreateStatic(&HandleEnabledChanged));

	static bool IsBeyond(float SleepDistance, float WakeDistance, bool bAsleep, double NearestPlayerSq)
	{
		// Two distances, so one standing on the line does not wake and sleep over and over.
		const double Distance = bAsleep ? WakeDistance : FMath::Max(SleepDistance, WakeDistance);
		return NearestPlayerSq > FMath::Square(Distance);
	}
}

bool FDAPerformanceRules::IsEnabled()
{
	return DAPerformancePrivate::CVarEnabled.GetValueOnGameThread();
}

FSimpleMulticastDelegate& FDAPerformanceRules::OnEnabledChanged()
{
	static FSimpleMulticastDelegate Delegate;
	return Delegate;
}

bool FDAPerformanceRules::FarEnoughToSleep(const FDAEnemyPerformance& Rules, bool bAsleep, double NearestPlayerSq)
{
	return Rules.bSleepWhenFar && DAPerformancePrivate::IsBeyond(Rules.SleepDistance, Rules.WakeDistance, bAsleep, NearestPlayerSq);
}

bool FDAPerformanceRules::FarEnoughToSleep(const FDATownAnimalPerformance& Rules, bool bAsleep, double NearestPlayerSq)
{
	return Rules.bSleepWhenFar && DAPerformancePrivate::IsBeyond(Rules.SleepDistance, Rules.WakeDistance, bAsleep, NearestPlayerSq);
}

bool FDAPerformanceRules::ShouldTurnSun(const FRotator& Current, const FRotator& Target, float StepDegrees)
{
	// The angle between the two directions: near the zenith the yaw alone can swing a long way for nothing.
	const double Degrees = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(FVector::DotProduct(Current.Vector(), Target.Vector()), -1.0, 1.0)));
	return Degrees > FMath::Max(0.01, static_cast<double>(StepDegrees));
}

bool FDAPerformanceRules::NeedsMinimapPicture(const FDAMinimapPerformance& Rules, const FMinimapView& Last, const FMinimapView& Wanted,
	float SecondsSinceLast, float BaseInterval)
{
	if (SecondsSinceLast < BaseInterval)
	{
		return false;
	}
	if (!Rules.bOnlyWhenChanged || SecondsSinceLast >= Rules.StandingInterval)
	{
		return true;
	}
	const bool bZoomed = !FMath::IsNearlyEqual(Last.WidthCm, Wanted.WidthCm, 1.0);
	const bool bTurned = FMath::Abs(FMath::FindDeltaAngleDegrees(Last.HeadingDegrees, Wanted.HeadingDegrees)) > Rules.MinTurn;
	if (bZoomed || bTurned)
	{
		return true;
	}
	const double Moved = FVector::Dist2D(Last.Centre, Wanted.Centre);
	return Moved > Rules.MinMove
		&& (SecondsSinceLast >= Rules.MovingInterval || Moved > Wanted.WidthCm * Rules.MaxDriftPercent / 100.0);
}

bool FDAPerformanceRules::IsGroundCover(const FDASceneryPerformance& Rules, bool bHasCollision, float DrawDistance)
{
	return !bHasCollision && DrawDistance > 0.f && DrawDistance <= Rules.GroundCoverMaxDrawDistance;
}
