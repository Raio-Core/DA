// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the world calendar, sun and moon. Pure functions, no world needed.
// Run: Window > Test Automation, filter "DA.Simulation.World", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Simulation.World;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

#include "World/DAWorldTime.h"

namespace DAWorldTimeTests
{
	constexpr EAutomationTestFlags WtTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr double WtHour = 3600.0;
	constexpr double WtDay = 86400.0;

	/** Midnight at the start of the year, no axial tilt, so the sun's path is the equinox path all year. */
	FDAWorldTimeRules FlatRules(float Latitude)
	{
		FDAWorldTimeRules Rules;
		Rules.StartHour = 0.f;
		Rules.StartDayOfYear = 0;
		Rules.AxialTiltDegrees = 0.f;
		Rules.LatitudeDegrees = Latitude;
		return Rules;
	}
}

using namespace DAWorldTimeTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldTimeNoonTest, "DA.Simulation.World.Sun.NoonAndMidnight", WtTestFlags)
bool FDAWorldTimeNoonTest::RunTest(const FString& Parameters)
{
	const FDAWorldTimeRules Rules = FlatRules(52.f);

	const FDASkyState Noon = FDAWorldTime::Compute(Rules, 12.0 * WtHour);
	TestEqual(TEXT("Noon is hour 12"), Noon.Hour, 12.f, 0.001f);
	TestEqual(TEXT("Noon sun stands 90 - latitude above the horizon"), Noon.SunElevationDegrees, 38.f, 0.05f);
	TestTrue(TEXT("Northern noon sun is in the south (-X)"), Noon.SunDirection.X < -0.5);
	TestTrue(TEXT("...and nearly on the meridian"), FMath::Abs(Noon.SunDirection.Y) < 0.01);
	TestEqual(TEXT("Direction is a unit vector"), Noon.SunDirection.Size(), 1.0, 0.0001);
	TestEqual(TEXT("Full daylight at noon"), Noon.Daylight, 1.f, 0.001f);
	TestEqual(TEXT("Day phase at noon"), static_cast<int32>(Noon.Phase), static_cast<int32>(EDADayPhase::Day));

	const FDASkyState Midnight = FDAWorldTime::Compute(Rules, 0.0);
	TestEqual(TEXT("Midnight sun is as far below as noon is above"), Midnight.SunElevationDegrees, -38.f, 0.05f);
	TestEqual(TEXT("No daylight at midnight"), Midnight.Daylight, 0.f, 0.001f);
	TestEqual(TEXT("Night phase at midnight"), static_cast<int32>(Midnight.Phase), static_cast<int32>(EDADayPhase::Night));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldTimeCompassTest, "DA.Simulation.World.Sun.RisesEastSetsWest", WtTestFlags)
bool FDAWorldTimeCompassTest::RunTest(const FString& Parameters)
{
	// On the equator at an equinox the sun rises due east at 06:00 and sets due west at 18:00.
	const FDAWorldTimeRules Rules = FlatRules(0.f);
	const FDASkyState Sunrise = FDAWorldTime::Compute(Rules, 6.0 * WtHour);
	TestEqual(TEXT("Sunrise on the horizon"), Sunrise.SunElevationDegrees, 0.f, 0.05f);
	TestTrue(TEXT("Sunrise is east (+Y)"), Sunrise.SunDirection.Y > 0.99);
	TestEqual(TEXT("Dawn phase when rising"), static_cast<int32>(Sunrise.Phase), static_cast<int32>(EDADayPhase::Dawn));

	const FDASkyState Sunset = FDAWorldTime::Compute(Rules, 18.0 * WtHour);
	TestTrue(TEXT("Sunset is west (-Y)"), Sunset.SunDirection.Y < -0.99);
	TestEqual(TEXT("Dusk phase when setting"), static_cast<int32>(Sunset.Phase), static_cast<int32>(EDADayPhase::Dusk));

	// Turning north to +Y turns every direction with it: the noon sun (south) now points to -Y.
	FDAWorldTimeRules Turned = FlatRules(52.f);
	Turned.NorthYawDegrees = 90.f;
	const FDASkyState TurnedNoon = FDAWorldTime::Compute(Turned, 12.0 * WtHour);
	TestTrue(TEXT("North yaw 90: noon sun points -Y"), TurnedNoon.SunDirection.Y < -0.5 && FMath::Abs(TurnedNoon.SunDirection.X) < 0.01);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldTimeSeasonTest, "DA.Simulation.World.Calendar.SeasonsAndTilt", WtTestFlags)
bool FDAWorldTimeSeasonTest::RunTest(const FString& Parameters)
{
	FDAWorldTimeRules Rules;
	Rules.StartHour = 12.f;
	Rules.StartDayOfYear = 0;
	Rules.DaysPerYear = 96;

	TestEqual(TEXT("Day 0 is spring"), static_cast<int32>(FDAWorldTime::SeasonAt(Rules, 0.0)), static_cast<int32>(EDASeason::Spring));
	TestEqual(TEXT("Day 24 is summer"), static_cast<int32>(FDAWorldTime::SeasonAt(Rules, 24.0 * WtDay)), static_cast<int32>(EDASeason::Summer));
	TestEqual(TEXT("Day 48 is autumn"), static_cast<int32>(FDAWorldTime::SeasonAt(Rules, 48.0 * WtDay)), static_cast<int32>(EDASeason::Autumn));
	TestEqual(TEXT("Day 72 is winter"), static_cast<int32>(FDAWorldTime::SeasonAt(Rules, 72.0 * WtDay)), static_cast<int32>(EDASeason::Winter));
	TestEqual(TEXT("Day 96 wraps to spring"), static_cast<int32>(FDAWorldTime::SeasonAt(Rules, 96.0 * WtDay)), static_cast<int32>(EDASeason::Spring));

	const FDASkyState Wrapped = FDAWorldTime::Compute(Rules, 96.0 * WtDay);
	TestEqual(TEXT("Day of year wraps"), Wrapped.DayOfYear, 0);
	TestEqual(TEXT("Day number keeps counting"), Wrapped.DayNumber, 96);

	// The sun climbs higher at midsummer noon than at midwinter noon.
	Rules.StartHour = 0.f;
	const FDASkyState Summer = FDAWorldTime::Compute(Rules, 24.0 * WtDay + 12.0 * WtHour);
	const FDASkyState Winter = FDAWorldTime::Compute(Rules, 72.0 * WtDay + 12.0 * WtHour);
	TestTrue(TEXT("Summer noon sun is higher"), Summer.SunElevationDegrees > Winter.SunElevationDegrees + 30.f);

	// The start offset shifts the calendar: begin on day 72 at 08:00.
	FDAWorldTimeRules Offset;
	Offset.StartHour = 8.f;
	Offset.StartDayOfYear = 72;
	const FDASkyState Start = FDAWorldTime::Compute(Offset, 0.0);
	TestEqual(TEXT("Starts at 08:00"), Start.Hour, 8.f, 0.001f);
	TestEqual(TEXT("Starts in winter"), static_cast<int32>(Start.Season), static_cast<int32>(EDASeason::Winter));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldTimeMoonTest, "DA.Simulation.World.Moon.PhaseAndPosition", WtTestFlags)
bool FDAWorldTimeMoonTest::RunTest(const FString& Parameters)
{
	FDAWorldTimeRules Rules = FlatRules(0.f);
	Rules.LunarCycleDays = 28.f;

	const FDASkyState New = FDAWorldTime::Compute(Rules, 0.0);
	TestEqual(TEXT("Phase 0 is new moon"), New.MoonPhase, 0.f, 0.001f);
	TestEqual(TEXT("New moon is dark"), New.MoonIllumination, 0.f, 0.001f);

	const FDASkyState Quarter = FDAWorldTime::Compute(Rules, 7.0 * WtDay);
	TestEqual(TEXT("A quarter cycle later"), Quarter.MoonPhase, 0.25f, 0.001f);
	TestEqual(TEXT("Half lit at first quarter"), Quarter.MoonIllumination, 0.5f, 0.001f);

	// Full moon at midnight on the equator, no tilt: straight overhead, opposite the sun.
	const FDASkyState Full = FDAWorldTime::Compute(Rules, 14.0 * WtDay);
	TestEqual(TEXT("Half a cycle is full moon"), Full.MoonPhase, 0.5f, 0.001f);
	TestEqual(TEXT("Full moon is fully lit"), Full.MoonIllumination, 1.f, 0.001f);
	TestEqual(TEXT("Full moon is overhead at midnight"), Full.MoonElevationDegrees, 90.f, 0.1f);
	TestTrue(TEXT("Sun and full moon are on opposite sides"), FVector::DotProduct(Full.SunDirection, Full.MoonDirection) < -0.99);

	// Cycle wraps.
	const FDASkyState Next = FDAWorldTime::Compute(Rules, 28.0 * WtDay);
	TestEqual(TEXT("Phase wraps after a full cycle"), Next.MoonPhase, 0.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldTimeInputTest, "DA.Simulation.World.Calendar.ClockIsWorldTimeAndBadInputIsSafe", WtTestFlags)
bool FDAWorldTimeInputTest::RunTest(const FString& Parameters)
{
	const FDAWorldTimeRules Rules;

	// The function takes world seconds and has no ratio: a world day is 86400 of them however fast they pass.
	const FDASkyState A = FDAWorldTime::Compute(Rules, 5.0 * WtHour);
	const FDASkyState B = FDAWorldTime::Compute(Rules, 5.0 * WtHour + WtDay);
	TestEqual(TEXT("Same hour a world day later"), A.Hour, B.Hour, 0.001f);
	TestEqual(TEXT("One day further on"), B.DayNumber, A.DayNumber + 1);

	const FDASkyState Zero = FDAWorldTime::Compute(Rules, 0.0);
	const FDASkyState Negative = FDAWorldTime::Compute(Rules, -5000.0);
	const FDASkyState NaN = FDAWorldTime::Compute(Rules, std::numeric_limits<double>::quiet_NaN());
	TestEqual(TEXT("Negative time counts as 0"), Negative.Hour, Zero.Hour, 0.0001f);
	TestEqual(TEXT("NaN time counts as 0"), NaN.Hour, Zero.Hour, 0.0001f);

	// Nonsense rules are clamped instead of dividing by zero.
	FDAWorldTimeRules Bad;
	Bad.DaysPerYear = 0;
	Bad.LunarCycleDays = 0.f;
	const FDASkyState Safe = FDAWorldTime::Compute(Bad, 100.0 * WtDay);
	TestTrue(TEXT("Bad rules give finite results"), FMath::IsFinite(Safe.SunElevationDegrees) && FMath::IsFinite(Safe.MoonPhase));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWorldTimeSkyClockTest, "DA.Simulation.World.Calendar.SkyClockSplitsTimeOfDayFromTheDate", WtTestFlags)
bool FDAWorldTimeSkyClockTest::RunTest(const FString& Parameters)
{
	FDAWorldTimeRules Rules = FlatRules(52.f);
	Rules.LunarCycleDays = 28.f;

	// Same world moment, two different times of day on the sky's own clock.
	const double WorldSeconds = 30.0 * WtDay + 3.0 * WtHour; // world 03:00 on day 30
	const FDASkyState Noon = FDAWorldTime::ComputeWithSkyClock(Rules, WorldSeconds, 0.5);
	const FDASkyState Midnight = FDAWorldTime::ComputeWithSkyClock(Rules, WorldSeconds, 0.0);
	TestEqual(TEXT("Sky noon: hour 12"), Noon.Hour, 12.f, 0.001f);
	TestEqual(TEXT("World hour is still 03:00"), Noon.WorldHour, 3.f, 0.001f);
	TestTrue(TEXT("The sun is up at sky noon and down at sky midnight"), Noon.SunElevationDegrees > 0.f && Midnight.SunElevationDegrees < 0.f);

	// Date, season and moon phase come from world time alone.
	TestEqual(TEXT("Same day number"), Noon.DayNumber, Midnight.DayNumber);
	TestEqual(TEXT("Same season"), static_cast<int32>(Noon.Season), static_cast<int32>(Midnight.Season));
	TestEqual(TEXT("Same moon phase"), Noon.MoonPhase, Midnight.MoonPhase, 0.0001f);
	TestEqual(TEXT("Moon phase is the world's (30 days + 3 h of a 28-day cycle)"), Noon.MoonPhase, static_cast<float>(FMath::Frac((30.0 + 3.0 / 24.0) / 28.0)), 0.001f);

	// With the sky on the world's own clock the two agree.
	const FDASkyState Plain = FDAWorldTime::Compute(Rules, WorldSeconds);
	const FDASkyState Same = FDAWorldTime::ComputeWithSkyClock(Rules, WorldSeconds, 3.0 / 24.0);
	TestEqual(TEXT("Matching fractions give the same sun"), Same.SunElevationDegrees, Plain.SunElevationDegrees, 0.001f);

	// Fractions outside 0..1 wrap, and nonsense falls back to the world clock.
	TestEqual(TEXT("1.5 wraps to 0.5"), FDAWorldTime::ComputeWithSkyClock(Rules, WorldSeconds, 1.5).Hour, 12.f, 0.001f);
	TestEqual(TEXT("-0.25 wraps to 0.75"), FDAWorldTime::ComputeWithSkyClock(Rules, WorldSeconds, -0.25).Hour, 18.f, 0.001f);
	TestEqual(TEXT("NaN falls back to the world clock"), FDAWorldTime::ComputeWithSkyClock(Rules, WorldSeconds, std::numeric_limits<double>::quiet_NaN()).Hour, 3.f, 0.001f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
