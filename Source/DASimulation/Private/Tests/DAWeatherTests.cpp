// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the seeded weather timeline and its blending. Pure C++, no world needed.
// Run: Window > Test Automation, filter "DA.Simulation.World.Weather", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Simulation.World.Weather;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#include <limits>

#if WITH_DEV_AUTOMATION_TESTS

#include "World/DAWeather.h"

namespace DAWeatherTests
{
	constexpr EAutomationTestFlags WxTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr double WxHour = 3600.0;
	constexpr double WxDay = 86400.0;
	const FName Heartland(TEXT("Region_Heartland"));
	const FName Borderland(TEXT("Region_Borderland"));

	/** Climate where only the given state can happen. */
	FDAClimate OnlyClimate(EDAWeatherState State)
	{
		FDAClimate Climate;
		Climate.Clear = Climate.Overcast = Climate.Rain = Climate.Storm = Climate.Fog = Climate.Snow = 0.f;
		switch (State)
		{
		case EDAWeatherState::Clear:    Climate.Clear = 1.f; break;
		case EDAWeatherState::Overcast: Climate.Overcast = 1.f; break;
		case EDAWeatherState::Rain:     Climate.Rain = 1.f; break;
		case EDAWeatherState::Storm:    Climate.Storm = 1.f; break;
		case EDAWeatherState::Fog:      Climate.Fog = 1.f; break;
		case EDAWeatherState::Snow:     Climate.Snow = 1.f; break;
		}
		return Climate;
	}

	/** The states of the first Count segments. */
	TArray<EDAWeatherState> CollectStates(const FDAWeatherRules& Rules, const FDAClimate& Climate, const FDAWorldTimeRules& TimeRules, FName Region, int32 Count)
	{
		FDAWeatherTimeline Timeline;
		Timeline.Reset(Rules, Climate, TimeRules, Region);
		TArray<EDAWeatherState> States;
		for (int32 Index = 0; Index < Count; ++Index)
		{
			States.Add(Timeline.GetCurrent().State);
			Timeline.AdvanceTo(Rules, Climate, TimeRules, Region, Timeline.GetCurrent().EndSeconds());
		}
		return States;
	}

	bool SameSegment(const FDAWeatherSegment& A, const FDAWeatherSegment& B)
	{
		return A.State == B.State && A.Intensity == B.Intensity && A.StartSeconds == B.StartSeconds && A.DurationSeconds == B.DurationSeconds;
	}
}

using namespace DAWeatherTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherReplayTest, "DA.Simulation.World.Weather.SameSeedReplaysExactly", WxTestFlags)
bool FDAWeatherReplayTest::RunTest(const FString& Parameters)
{
	const FDAWeatherRules Rules;
	const FDAClimate Climate;
	const FDAWorldTimeRules TimeRules;

	// One long jump and many short hops end in the same place.
	FDAWeatherTimeline Jump;
	Jump.Reset(Rules, Climate, TimeRules, Heartland);
	Jump.AdvanceTo(Rules, Climate, TimeRules, Heartland, 40.0 * WxDay);

	FDAWeatherTimeline Hops;
	Hops.Reset(Rules, Climate, TimeRules, Heartland);
	for (double Time = 0.0; Time <= 40.0 * WxDay; Time += 20.0 * 60.0)
	{
		Hops.AdvanceTo(Rules, Climate, TimeRules, Heartland, Time);
	}
	Hops.AdvanceTo(Rules, Climate, TimeRules, Heartland, 40.0 * WxDay);

	TestEqual(TEXT("Same segment index"), Jump.GetSegmentIndex(), Hops.GetSegmentIndex());
	TestTrue(TEXT("Same current segment"), SameSegment(Jump.GetCurrent(), Hops.GetCurrent()));
	TestTrue(TEXT("Same next segment"), SameSegment(Jump.GetNext(), Hops.GetNext()));

	// A second timeline from scratch (a replay) agrees on the whole sequence.
	TestTrue(TEXT("Replay gives the same 100 states"),
		CollectStates(Rules, Climate, TimeRules, Heartland, 100) == CollectStates(Rules, Climate, TimeRules, Heartland, 100));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherVarietyTest, "DA.Simulation.World.Weather.SeedAndRegionChangeTheSequence", WxTestFlags)
bool FDAWeatherVarietyTest::RunTest(const FString& Parameters)
{
	FDAWeatherRules Rules;
	const FDAClimate Climate;
	const FDAWorldTimeRules TimeRules;

	const TArray<EDAWeatherState> Home = CollectStates(Rules, Climate, TimeRules, Heartland, 60);
	TestTrue(TEXT("Another region gets different weather"), Home != CollectStates(Rules, Climate, TimeRules, Borderland, 60));
	TestTrue(TEXT("Region names are not case sensitive for the roll"), Home == CollectStates(Rules, Climate, TimeRules, FName(TEXT("region_heartland")), 60));

	Rules.Seed += 1;
	TestTrue(TEXT("Another seed gets different weather"), Home != CollectStates(Rules, Climate, TimeRules, Heartland, 60));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherSegmentsTest, "DA.Simulation.World.Weather.SegmentsAreContiguousAndInRange", WxTestFlags)
bool FDAWeatherSegmentsTest::RunTest(const FString& Parameters)
{
	FDAWeatherRules Rules;
	Rules.MinSegmentHours = 3.f;
	Rules.MaxSegmentHours = 12.f;
	Rules.MinIntensity = 0.4f;
	const FDAClimate Climate;
	const FDAWorldTimeRules TimeRules;

	FDAWeatherTimeline Timeline;
	Timeline.Reset(Rules, Climate, TimeRules, Heartland);
	TestEqual(TEXT("Segment 0 starts at world second 0"), Timeline.GetCurrent().StartSeconds, 0.0);

	bool bAllInRange = true;
	bool bContiguous = true;
	int32 Segments = 0;
	for (; Segments < 300; ++Segments)
	{
		const FDAWeatherSegment& Current = Timeline.GetCurrent();
		const FDAWeatherSegment& Next = Timeline.GetNext();
		bAllInRange &= Current.DurationSeconds >= 3.0 * WxHour && Current.DurationSeconds <= 12.0 * WxHour;
		bAllInRange &= Current.Intensity >= 0.4f && Current.Intensity <= 1.f;
		bContiguous &= FMath::IsNearlyEqual(Current.EndSeconds(), Next.StartSeconds);
		Timeline.AdvanceTo(Rules, Climate, TimeRules, Heartland, Current.EndSeconds());
	}
	TestTrue(TEXT("Lengths and strengths stay inside the rules"), bAllInRange);
	TestTrue(TEXT("Each segment ends where the next begins"), bContiguous);
	TestEqual(TEXT("Advanced one segment at a time"), Timeline.GetSegmentIndex(), 300);

	// Time only moves forward.
	const FDAWeatherSegment Before = Timeline.GetCurrent();
	TestEqual(TEXT("Going back in time passes no segments"), Timeline.AdvanceTo(Rules, Climate, TimeRules, Heartland, 10.0), 0);
	TestTrue(TEXT("...and changes nothing"), SameSegment(Before, Timeline.GetCurrent()));
	TestEqual(TEXT("NaN time passes no segments"), Timeline.AdvanceTo(Rules, Climate, TimeRules, Heartland, std::numeric_limits<double>::quiet_NaN()), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherClimateTest, "DA.Simulation.World.Weather.ClimateAndSeasonShapeTheRoll", WxTestFlags)
bool FDAWeatherClimateTest::RunTest(const FString& Parameters)
{
	const FDAWorldTimeRules TimeRules;
	FDAWeatherRules Rules;
	Rules.RepeatWeightScale = 1.f;

	// A climate that allows one state only gives that state.
	const TArray<EDAWeatherState> FogStates = CollectStates(Rules, OnlyClimate(EDAWeatherState::Fog), TimeRules, Heartland, 40);
	TestEqual(TEXT("Fog-only climate is always fog"), FogStates.FilterByPredicate([](EDAWeatherState S) { return S == EDAWeatherState::Fog; }).Num(), 40);

	// No weights at all falls back to clear instead of failing.
	FDAClimate Empty = OnlyClimate(EDAWeatherState::Clear);
	Empty.Clear = 0.f;
	TestTrue(TEXT("Empty climate falls back to clear"), CollectStates(Rules, Empty, TimeRules, Heartland, 5)[0] == EDAWeatherState::Clear);

	// Snow-only climate in midsummer (scale 0) never snows; in midwinter it always does.
	FDAWorldTimeRules Summer;
	Summer.StartDayOfYear = 36; // mid summer of a 96-day year; a few days of segments stay inside the season
	FDAWorldTimeRules Winter;
	Winter.StartDayOfYear = 84;
	const TArray<EDAWeatherState> SummerStates = CollectStates(Rules, OnlyClimate(EDAWeatherState::Snow), Summer, Heartland, 10);
	TestEqual(TEXT("No snow in summer"), SummerStates.FilterByPredicate([](EDAWeatherState S) { return S == EDAWeatherState::Snow; }).Num(), 0);
	const TArray<EDAWeatherState> WinterStates = CollectStates(Rules, OnlyClimate(EDAWeatherState::Snow), Winter, Heartland, 10);
	TestEqual(TEXT("Snow in winter"), WinterStates.FilterByPredicate([](EDAWeatherState S) { return S == EDAWeatherState::Snow; }).Num(), 10);

	// A year of default weather visits every state, so no state is unreachable.
	const TArray<EDAWeatherState> Year = CollectStates(FDAWeatherRules(), FDAClimate(), TimeRules, Heartland, 1500);
	for (int32 State = 0; State < DANumWeatherStates; ++State)
	{
		TestTrue(*FString::Printf(TEXT("State %d appears"), State), Year.Contains(static_cast<EDAWeatherState>(State)));
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherBlendTest, "DA.Simulation.World.Weather.TransitionsBlendSmoothly", WxTestFlags)
bool FDAWeatherBlendTest::RunTest(const FString& Parameters)
{
	FDAWeatherSegment Current;
	Current.State = EDAWeatherState::Clear;
	Current.Intensity = 1.f;
	Current.StartSeconds = 0.0;
	Current.DurationSeconds = 10000.0;
	FDAWeatherSegment Next;
	Next.State = EDAWeatherState::Rain;
	Next.Intensity = 1.f;
	Next.StartSeconds = 10000.0;
	Next.DurationSeconds = 10000.0;
	const double Transition = 2000.0;

	const FDAWeatherReport Steady = FDAWeatherTimeline::Evaluate(Current, Next, 5000.0, Transition);
	TestEqual(TEXT("Steady: state is current"), static_cast<int32>(Steady.State), static_cast<int32>(EDAWeatherState::Clear));
	TestEqual(TEXT("Steady: next is reported"), static_cast<int32>(Steady.NextState), static_cast<int32>(EDAWeatherState::Rain));
	TestEqual(TEXT("Steady: no blend"), Steady.TransitionAlpha, 0.f, 0.0001f);
	TestEqual(TEXT("Steady: no rain"), Steady.Look.Rain, 0.f, 0.0001f);

	const FDAWeatherReport Middle = FDAWeatherTimeline::Evaluate(Current, Next, 9000.0, Transition);
	TestEqual(TEXT("Halfway through the transition"), Middle.TransitionAlpha, 0.5f, 0.001f);
	TestEqual(TEXT("Rain is half in"), Middle.Look.Rain, 0.5f * FDAWeatherLook::Default(EDAWeatherState::Rain).Rain, 0.001f);

	const FDAWeatherReport End = FDAWeatherTimeline::Evaluate(Current, Next, 10000.0, Transition);
	TestEqual(TEXT("End of segment is fully the next look"), End.TransitionAlpha, 1.f, 0.0001f);
	TestEqual(TEXT("Full rain"), End.Look.Rain, FDAWeatherLook::Default(EDAWeatherState::Rain).Rain, 0.0001f);

	// The blend never starts earlier than half the segment, however long the transition is set.
	const FDAWeatherReport Capped = FDAWeatherTimeline::Evaluate(Current, Next, 7500.0, 1.0e9);
	TestEqual(TEXT("Transition capped at half the segment"), Capped.TransitionAlpha, 0.5f, 0.001f);
	TestEqual(TEXT("Not blending in the first half"), FDAWeatherTimeline::Evaluate(Current, Next, 4000.0, 1.0e9).TransitionAlpha, 0.f, 0.0001f);

	// Zero transition: a hard cut at the end.
	TestEqual(TEXT("No transition window, no early blend"), FDAWeatherTimeline::Evaluate(Current, Next, 9999.0, 0.0).TransitionAlpha, 0.f, 0.0001f);

	// Intensity scales a state towards clear sky.
	Current.State = EDAWeatherState::Rain;
	Current.Intensity = 0.5f;
	const FDAWeatherReport Light = FDAWeatherTimeline::Evaluate(Current, Next, 100.0, Transition);
	TestEqual(TEXT("Half-strength rain"), Light.Look.Rain, 0.5f * FDAWeatherLook::Default(EDAWeatherState::Rain).Rain, 0.001f);

	// A project override replaces the built-in look.
	TMap<EDAWeatherState, FDAWeatherLook> Overrides;
	FDAWeatherLook Custom;
	Custom.Rain = 0.9f;
	Overrides.Add(EDAWeatherState::Rain, Custom);
	Current.Intensity = 1.f;
	TestEqual(TEXT("Override used"), FDAWeatherTimeline::Evaluate(Current, Next, 100.0, Transition, &Overrides).Look.Rain, 0.9f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeatherForceTest, "DA.Simulation.World.Weather.ForcedWeatherHoldsThenCarriesOn", WxTestFlags)
bool FDAWeatherForceTest::RunTest(const FString& Parameters)
{
	const FDAWeatherRules Rules;
	const FDAClimate Climate = OnlyClimate(EDAWeatherState::Clear);
	const FDAWorldTimeRules TimeRules;

	FDAWeatherTimeline Timeline;
	Timeline.Reset(Rules, Climate, TimeRules, Heartland);
	Timeline.AdvanceTo(Rules, Climate, TimeRules, Heartland, 5.0 * WxDay);

	const double Now = 5.0 * WxDay + 2.0 * WxHour;
	Timeline.ForceCurrent(Rules, Climate, TimeRules, Heartland, EDAWeatherState::Storm, 0.7f, Now, 4.0 * WxHour);
	TestEqual(TEXT("Forced state"), Timeline.GetCurrent().State, EDAWeatherState::Storm);
	TestEqual(TEXT("Starts now"), Timeline.GetCurrent().StartSeconds, Now);
	TestTrue(TEXT("Intensity kept"), FMath::IsNearlyEqual(Timeline.GetCurrent().Intensity, 0.7f));
	TestEqual(TEXT("Next follows on"), Timeline.GetNext().StartSeconds, Now + 4.0 * WxHour);

	Timeline.AdvanceTo(Rules, Climate, TimeRules, Heartland, Now + 3.0 * WxHour);
	TestEqual(TEXT("Holds for its length"), Timeline.GetCurrent().State, EDAWeatherState::Storm);

	Timeline.AdvanceTo(Rules, Climate, TimeRules, Heartland, Now + 5.0 * WxHour);
	TestEqual(TEXT("Seeded weather carries on after"), Timeline.GetCurrent().State, EDAWeatherState::Clear);

	// Too short a length is stretched to the shortest segment, so the chain always moves forward.
	Timeline.ForceCurrent(Rules, Climate, TimeRules, Heartland, EDAWeatherState::Fog, 1.f, Now + 6.0 * WxHour, 1.0);
	TestTrue(TEXT("Minimum length"), Timeline.GetCurrent().DurationSeconds >= Rules.MinSegmentSeconds());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
