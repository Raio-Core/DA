// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DAWorldTime.h"

namespace DAWorldTimePrivate
{
	constexpr double TwoPi = 2.0 * UE_DOUBLE_PI;

	FDASkyState ComputeInternal(const FDAWorldTimeRules& Rules, double WorldSeconds, const double* SkyDayFraction);

	double SanitizeSeconds(double Seconds)
	{
		return FMath::IsFinite(Seconds) ? FMath::Max(0.0, Seconds) : 0.0;
	}

	/** Non-negative remainder. */
	int32 Wrap(int64 Value, int32 Modulus)
	{
		const int64 Result = Value % Modulus;
		return static_cast<int32>(Result < 0 ? Result + Modulus : Result);
	}

	/**
	 * Direction to a body with declination Dec and hour angle H (0 at its highest point, negative before it)
	 * for an observer at latitude Lat, in (north, east, up) order, then turned by the world's north yaw into UE axes.
	 * Elevation comes back in degrees.
	 */
	FVector Direction(double Dec, double HourAngle, double Lat, double NorthYawRadians, float& OutElevationDegrees)
	{
		const double North = FMath::Sin(Dec) * FMath::Cos(Lat) - FMath::Cos(Dec) * FMath::Cos(HourAngle) * FMath::Sin(Lat);
		const double East = -FMath::Cos(Dec) * FMath::Sin(HourAngle);
		const double Up = FMath::Sin(Lat) * FMath::Sin(Dec) + FMath::Cos(Lat) * FMath::Cos(Dec) * FMath::Cos(HourAngle);

		OutElevationDegrees = static_cast<float>(FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(Up, -1.0, 1.0))));

		// UE: +X north, +Y east, +Z up. Yaw turns the whole compass around Z.
		const double Cos = FMath::Cos(NorthYawRadians);
		const double Sin = FMath::Sin(NorthYawRadians);
		const FVector Result(North * Cos - East * Sin, North * Sin + East * Cos, Up);
		return Result.GetSafeNormal();
	}
}

double FDAWorldTimeRules::ToCalendarSeconds(double WorldSeconds) const
{
	return DAWorldTimePrivate::SanitizeSeconds(WorldSeconds)
		+ FMath::Clamp<double>(StartHour, 0.0, 24.0) * 3600.0
		+ FMath::Max(0, StartDayOfYear) * SecondsPerDay;
}

EDASeason FDAWorldTime::SeasonAt(const FDAWorldTimeRules& Rules, double WorldSeconds)
{
	const int32 DaysPerYear = FMath::Max(4, Rules.DaysPerYear);
	const double Calendar = Rules.ToCalendarSeconds(WorldSeconds);
	const int64 Day = static_cast<int64>(FMath::FloorToDouble(Calendar / FDAWorldTimeRules::SecondsPerDay));
	const int32 DayOfYear = DAWorldTimePrivate::Wrap(Day, DaysPerYear);
	return static_cast<EDASeason>(FMath::Clamp((DayOfYear * 4) / DaysPerYear, 0, 3));
}

FDASkyState FDAWorldTime::Compute(const FDAWorldTimeRules& Rules, double WorldSeconds)
{
	return DAWorldTimePrivate::ComputeInternal(Rules, WorldSeconds, nullptr);
}

FDASkyState FDAWorldTime::ComputeWithSkyClock(const FDAWorldTimeRules& Rules, double WorldSeconds, double SkyDayFraction)
{
	return DAWorldTimePrivate::ComputeInternal(Rules, WorldSeconds, &SkyDayFraction);
}

FDASkyState DAWorldTimePrivate::ComputeInternal(const FDAWorldTimeRules& Rules, double WorldSeconds, const double* SkyDayFraction)
{

	const int32 DaysPerYear = FMath::Max(4, Rules.DaysPerYear);
	const double LunarCycleDays = FMath::Max(2.0, static_cast<double>(Rules.LunarCycleDays));

	const double Calendar = Rules.ToCalendarSeconds(WorldSeconds);
	const double DayExact = Calendar / FDAWorldTimeRules::SecondsPerDay;
	const double DayWhole = FMath::FloorToDouble(DayExact);
	const double DayFraction = DayExact - DayWhole;
	// What the sun and moon show: the sky's own time of day if given, else the world's.
	double SkyFraction = DayFraction;
	if (SkyDayFraction && FMath::IsFinite(*SkyDayFraction))
	{
		SkyFraction = *SkyDayFraction - FMath::FloorToDouble(*SkyDayFraction);
	}

	FDASkyState State;
	State.DayNumber = static_cast<int32>(FMath::Min(DayWhole, static_cast<double>(MAX_int32)));
	State.DayOfYear = Wrap(static_cast<int64>(DayWhole), DaysPerYear);
	State.Season = static_cast<EDASeason>(FMath::Clamp((State.DayOfYear * 4) / DaysPerYear, 0, 3));
	State.Hour = static_cast<float>(FMath::Min(SkyFraction * 24.0, 23.9999));
	State.WorldHour = static_cast<float>(FMath::Min(DayFraction * 24.0, 23.9999));

	// Sun: declination swings with the year (0 at the spring equinox, highest at midsummer).
	const double YearFraction = (State.DayOfYear + DayFraction) / DaysPerYear;
	const double Tilt = FMath::DegreesToRadians(static_cast<double>(Rules.AxialTiltDegrees));
	const double SunDec = Tilt * FMath::Sin(TwoPi * YearFraction);
	const double Lat = FMath::DegreesToRadians(static_cast<double>(Rules.LatitudeDegrees));
	const double Yaw = FMath::DegreesToRadians(static_cast<double>(Rules.NorthYawDegrees));
	const double SunHourAngle = (SkyFraction - 0.5) * TwoPi;

	State.SunDirection = Direction(SunDec, SunHourAngle, Lat, Yaw, State.SunElevationDegrees);

	// Moon: phase 0 is new (with the sun), 0.5 is full (opposite it). The moon trails the sun's hour angle by
	// the phase angle, which makes it rise later each day, and its declination swings against the sun's.
	const double PhaseExact = (DayWhole + DayFraction) / LunarCycleDays;
	State.MoonPhase = static_cast<float>(PhaseExact - FMath::FloorToDouble(PhaseExact));
	const double PhaseAngle = TwoPi * State.MoonPhase;
	State.MoonIllumination = static_cast<float>((1.0 - FMath::Cos(PhaseAngle)) * 0.5);
	State.MoonDirection = Direction(SunDec * FMath::Cos(PhaseAngle), SunHourAngle - PhaseAngle, Lat, Yaw, State.MoonElevationDegrees);

	// Twilight runs from 6 degrees below the horizon to 6 above.
	State.Daylight = FMath::SmoothStep(-6.f, 6.f, State.SunElevationDegrees);
	if (State.SunElevationDegrees >= 6.f)
	{
		State.Phase = EDADayPhase::Day;
	}
	else if (State.SunElevationDegrees <= -6.f)
	{
		State.Phase = EDADayPhase::Night;
	}
	else
	{
		State.Phase = SunHourAngle < 0.0 ? EDADayPhase::Dawn : EDADayPhase::Dusk;
	}
	return State;
}
