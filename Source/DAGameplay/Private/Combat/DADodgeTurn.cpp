// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DADodgeTurn.h"

void FDADodgeTurn::Start(double Now, float InFromYaw, float RollYaw, float Seconds)
{
	Phase = EPhase::Rolling;
	StartTime = Now;
	TurnSeconds = FMath::Max(0.f, Seconds);
	OriginalYaw = InFromYaw;
	FromYaw = InFromYaw;
	ToYaw = RollYaw;
}

void FDADodgeTurn::TurnBack(double Now, float CurrentYaw, float TargetYaw)
{
	Phase = EPhase::TurningBack;
	StartTime = Now;
	FromYaw = CurrentYaw;
	ToYaw = TargetYaw;
}

float FDADodgeTurn::GetAlpha(double Now) const
{
	return TurnSeconds > 0.f ? static_cast<float>(FMath::Clamp((Now - StartTime) / TurnSeconds, 0.0, 1.0)) : 1.f;
}

bool FDADodgeTurn::IsFinished(double Now) const
{
	return Phase == EPhase::TurningBack && GetAlpha(Now) >= 1.f;
}

float FDADodgeTurn::GetYaw(double Now) const
{
	// The short way round.
	return FRotator3f::NormalizeAxis(FromYaw + FRotator3f::NormalizeAxis(ToYaw - FromYaw) * GetAlpha(Now));
}
