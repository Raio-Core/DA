// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DABellLogic.h"

namespace DABellLogicPrivate
{
	constexpr float MinInterval = 0.1f;

	bool RingsOnDay(const FDABellToll& Toll, double Hours)
	{
		return FMath::FloorToInt64(Hours / 24.0) % FMath::Max(1, Toll.EveryDays) == 0;
	}
}

bool FDABellLogic::IsDue(const FDABellToll& Toll, const FDABellMoment& Before, const FDABellMoment& Now, double MaxLateHours)
{
	if (!Toll.bEnabled || Now.Hours <= Before.Hours)
	{
		return false;
	}
	switch (Toll.Trigger)
	{
	case EDABellTrigger::AtHour:
	{
		const double Last = FMath::FloorToDouble((Now.Hours - Toll.Hour) / 24.0) * 24.0 + Toll.Hour;
		return Last > Before.Hours && Now.Hours - Last <= MaxLateHours && DABellLogicPrivate::RingsOnDay(Toll, Last);
	}
	case EDABellTrigger::EveryHour:
	{
		const double Last = FMath::FloorToDouble(Now.Hours);
		if (Last <= Before.Hours || Now.Hours - Last > MaxLateHours || !DABellLogicPrivate::RingsOnDay(Toll, Last))
		{
			return false;
		}
		const int32 OfDay = static_cast<int32>(FMath::FloorToInt64(Last) % 24);
		return Toll.FirstHour <= Toll.LastHour
			? OfDay >= Toll.FirstHour && OfDay <= Toll.LastHour
			: OfDay >= Toll.FirstHour || OfDay <= Toll.LastHour;
	}
	case EDABellTrigger::SunRises:
	case EDABellTrigger::SunSets:
	{
		const bool bPassed = Toll.Trigger == EDABellTrigger::SunRises
			? Before.SunDegrees < Toll.SunDegrees && Now.SunDegrees >= Toll.SunDegrees
			: Before.SunDegrees > Toll.SunDegrees && Now.SunDegrees <= Toll.SunDegrees;
		// Where in a long jump the sun passed is not known, so the whole jump counts as the delay.
		return bPassed && Now.Hours - Before.Hours <= MaxLateHours && DABellLogicPrivate::RingsOnDay(Toll, Now.Hours);
	}
	case EDABellTrigger::PlayerArrives:
	default:
		return false;
	}
}

int32 FDABellLogic::CountStrikes(const FDABellToll& Toll, double Hours)
{
	if (!Toll.bStrikeTheHour)
	{
		return FMath::Max(1, Toll.Strikes);
	}
	const int32 OfTwelve = static_cast<int32>(FMath::FloorToInt64(FMath::Max(0.0, Hours)) % 12);
	return OfTwelve == 0 ? 12 : OfTwelve;
}

int32 FDABellLogic::StrikesBy(double Elapsed, int32 Strikes, float Interval)
{
	const double Gap = FMath::Max(DABellLogicPrivate::MinInterval, Interval);
	return static_cast<int32>(FMath::Clamp(FMath::FloorToDouble(Elapsed / Gap - 0.25) + 1.0, 0.0, static_cast<double>(FMath::Max(0, Strikes))));
}

double FDABellLogic::RingSeconds(int32 Strikes, float Interval)
{
	return Strikes > 0 ? (Strikes - 0.75) * FMath::Max(DABellLogicPrivate::MinInterval, Interval) : 0.0;
}

float FDABellLogic::SwingDegrees(double Elapsed, int32 Strikes, float Interval, float MaxDegrees, float SettleSeconds)
{
	const double Ring = RingSeconds(Strikes, Interval);
	const double End = Ring + FMath::Max(0.f, SettleSeconds);
	if (Elapsed <= 0.0 || Elapsed >= End)
	{
		return 0.f;
	}
	const double Gap = FMath::Max(DABellLogicPrivate::MinInterval, Interval);
	// Elapsed < End, so SettleSeconds is above 0 whenever the ringing is over.
	const double Strength = Elapsed <= Ring ? 1.0 : FMath::Square((End - Elapsed) / SettleSeconds);
	return static_cast<float>(MaxDegrees * Strength * FMath::Sin(UE_DOUBLE_TWO_PI * Elapsed / Gap));
}
