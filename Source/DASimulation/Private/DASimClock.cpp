// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DASimClock.h"

FDASimClock::FDASimClock(double InTimeRatio, double InStepSimSeconds, int32 InMaxStepsPerAdvance)
{
	Configure(InTimeRatio, InStepSimSeconds, InMaxStepsPerAdvance);
}

void FDASimClock::Configure(double InTimeRatio, double InStepSimSeconds, int32 InMaxStepsPerAdvance)
{
	TimeRatio = FMath::IsFinite(InTimeRatio) ? FMath::Max(0.0, InTimeRatio) : DefaultTimeRatio;
	StepSimSeconds = FMath::IsFinite(InStepSimSeconds) ? FMath::Max(1.0, InStepSimSeconds) : DefaultStepSimSeconds;
	MaxStepsPerAdvance = FMath::Max(1, InMaxStepsPerAdvance);
	// A shorter step must not leave more than one step pending.
	PendingSimSeconds = FMath::Min(PendingSimSeconds, StepSimSeconds);
}

int32 FDASimClock::Advance(double RealSeconds)
{
	if (!FMath::IsFinite(RealSeconds) || RealSeconds <= 0.0)
	{
		return 0;
	}

	PendingSimSeconds += ToSimSeconds(RealSeconds);

	const double WholeSteps = FMath::FloorToDouble(PendingSimSeconds / StepSimSeconds);
	if (WholeSteps <= 0.0)
	{
		return 0;
	}

	const int32 Steps = static_cast<int32>(FMath::Min<double>(WholeSteps, MaxStepsPerAdvance));
	PendingSimSeconds -= Steps * StepSimSeconds;

	if (WholeSteps > MaxStepsPerAdvance)
	{
		// Drop everything past the cap except the partial step, so one hitch can't snowball.
		const double Partial = FMath::Fmod(PendingSimSeconds, StepSimSeconds);
		DroppedSimSeconds += PendingSimSeconds - Partial;
		PendingSimSeconds = Partial;
	}

	// Guard against rounding leaving a hair under zero.
	PendingSimSeconds = FMath::Max(0.0, PendingSimSeconds);
	return Steps;
}
