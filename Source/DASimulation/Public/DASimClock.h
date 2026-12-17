// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Turns real time into fixed simulation steps. Plain C++ so it can be tested without a world.
 *
 * Real seconds are multiplied by TimeRatio (4 = four sim seconds per real second, so a sim day lasts
 * six real hours) and gathered until a whole step's worth of sim time is ready. The simulation always
 * advances in steps of exactly StepSimSeconds, which keeps it deterministic regardless of frame rate.
 *
 * MaxStepsPerAdvance stops a long hitch (or a breakpoint) from running hundreds of steps in one frame.
 * Time beyond that cap is dropped and counted in DroppedSimSeconds, so the world runs slow rather than freezing.
 */
class DASIMULATION_API FDASimClock
{
public:
	static constexpr double DefaultTimeRatio = 4.0;
	static constexpr double DefaultStepSimSeconds = 60.0;
	static constexpr int32 DefaultMaxStepsPerAdvance = 8;

	FDASimClock() = default;
	FDASimClock(double InTimeRatio, double InStepSimSeconds, int32 InMaxStepsPerAdvance);

	/** Sets the rules. Bad values are clamped: ratio >= 0, step >= 1 sim second, max steps >= 1. Keeps elapsed time. */
	void Configure(double InTimeRatio, double InStepSimSeconds, int32 InMaxStepsPerAdvance);

	/** Adds real time and returns how many steps to run now. Negative or non-finite input counts as 0. */
	int32 Advance(double RealSeconds);

	/** Sim seconds that real seconds turn into at the current ratio. */
	double ToSimSeconds(double RealSeconds) const { return RealSeconds * TimeRatio; }

	double GetTimeRatio() const { return TimeRatio; }
	double GetStepSimSeconds() const { return StepSimSeconds; }
	int32 GetMaxStepsPerAdvance() const { return MaxStepsPerAdvance; }

	/** Sim time waiting for the next step, always less than one step. */
	double GetPendingSimSeconds() const { return PendingSimSeconds; }

	/** Sim time thrown away by the per-advance cap since the clock was made. */
	double GetDroppedSimSeconds() const { return DroppedSimSeconds; }

private:
	double TimeRatio = DefaultTimeRatio;
	double StepSimSeconds = DefaultStepSimSeconds;
	int32 MaxStepsPerAdvance = DefaultMaxStepsPerAdvance;
	double PendingSimSeconds = 0.0;
	double DroppedSimSeconds = 0.0;
};
