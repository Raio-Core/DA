// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for who an NPC body glances at. No world needed.
// Run: Automation RunTests DA.Simulation.NpcBody.Glance

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "SimulationNpc/DANpcGlance.h"

namespace DANpcGlanceTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDANpcGlanceSettings MakeSettings()
	{
		FDANpcGlanceSettings Settings;
		Settings.NoticeRange = 700.f;
		Settings.NoticeHalfAngle = 100.f;
		Settings.MinGlanceSeconds = 2.f;
		Settings.MaxGlanceSeconds = 2.f;
		Settings.MinCooldownSeconds = 5.f;
		Settings.MaxCooldownSeconds = 5.f;
		Settings.Look.MaxHeadYaw = 65.f;
		Settings.Look.MaxEyeYaw = 20.f;
		Settings.Look.ReleaseMargin = 15.f;
		return Settings;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGlancePickTest, "DA.Simulation.NpcBody.Glance.PicksNearestInView", DANpcGlanceTests::TestFlags)
bool FDANpcGlancePickTest::RunTest(const FString& Parameters)
{
	const FDANpcGlanceSettings Settings = DANpcGlanceTests::MakeSettings();
	FDANpcGlanceState State;
	TArray<FDANpcGlanceCandidate> Candidates;
	Candidates.Emplace(1, 500.f, FDALookAngles(10.f, 0.f));
	Candidates.Emplace(2, 300.f, FDALookAngles(-30.f, 5.f));
	Candidates.Emplace(3, 100.f, FDALookAngles(170.f, 0.f)); // Closest, but behind.
	Candidates.Emplace(4, 900.f, FDALookAngles(0.f, 0.f));   // In front, but out of range.
	TestEqual(TEXT("Nearest in range and in view"), FDANpcGlance::Update(State, Candidates, 0.0, Settings), 2);

	FDANpcGlanceState Tie;
	TArray<FDANpcGlanceCandidate> Tied;
	Tied.Emplace(9, 200.f, FDALookAngles(0.f, 0.f));
	Tied.Emplace(5, 200.f, FDALookAngles(5.f, 0.f));
	TestEqual(TEXT("Tie: lowest key"), FDANpcGlance::Update(Tie, Tied, 0.0, Settings), 5);

	FDANpcGlanceState Nobody;
	TArray<FDANpcGlanceCandidate> Behind;
	Behind.Emplace(1, 200.f, FDALookAngles(150.f, 0.f));
	Behind.Emplace(2, 1200.f, FDALookAngles(0.f, 0.f));
	TestEqual(TEXT("Behind or far: nobody"), FDANpcGlance::Update(Nobody, Behind, 0.0, Settings), INDEX_NONE);

	// In the notice cone (100) but past what head and eyes can reach (65 + 20 + 15 = 100, walking scales the head).
	FDANpcGlanceState Walking;
	TArray<FDANpcGlanceCandidate> Side;
	Side.Emplace(1, 200.f, FDALookAngles(95.f, 0.f));
	TestEqual(TEXT("Standing: can turn that far"), FDANpcGlance::Update(Walking, Side, 0.0, Settings, 1.f), 1);
	FDANpcGlanceState Walking2;
	TestEqual(TEXT("Walking: can't"), FDANpcGlance::Update(Walking2, Side, 0.0, Settings, 0.5f), INDEX_NONE);

	// A narrow notice cone: someone off to the side doesn't catch the eye, though the head could turn that far.
	FDANpcGlanceSettings Narrow = Settings;
	Narrow.NoticeHalfAngle = 45.f;
	FDANpcGlanceState NarrowState;
	TArray<FDANpcGlanceCandidate> Aside;
	Aside.Emplace(1, 200.f, FDALookAngles(60.f, 0.f));
	TestEqual(TEXT("Outside the notice cone: nobody"), FDANpcGlance::Update(NarrowState, Aside, 0.0, Narrow), INDEX_NONE);
	Aside[0].Angles.Yaw = -40.f;
	TestEqual(TEXT("Inside it: noticed"), FDANpcGlance::Update(NarrowState, Aside, 0.0, Narrow), 1);

	FDANpcGlanceSettings Off = Settings;
	Off.bEnabled = false;
	FDANpcGlanceState Disabled;
	TestEqual(TEXT("Disabled: nobody"), FDANpcGlance::Update(Disabled, Candidates, 0.0, Off), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGlanceTimingTest, "DA.Simulation.NpcBody.Glance.GlanceThenCooldown", DANpcGlanceTests::TestFlags)
bool FDANpcGlanceTimingTest::RunTest(const FString& Parameters)
{
	const FDANpcGlanceSettings Settings = DANpcGlanceTests::MakeSettings();
	FDANpcGlanceState State;
	TArray<FDANpcGlanceCandidate> Candidates;
	Candidates.Emplace(7, 300.f, FDALookAngles(0.f, 0.f));

	TestEqual(TEXT("t=0 starts a glance"), FDANpcGlance::Update(State, Candidates, 0.0, Settings), 7);
	TestEqual(TEXT("t=1.9 still looking"), FDANpcGlance::Update(State, Candidates, 1.9, Settings), 7);

	// Someone closer arrives mid-glance: the NPC finishes looking at who it was looking at.
	TArray<FDANpcGlanceCandidate> Busier = Candidates;
	Busier.Emplace(3, 100.f, FDALookAngles(0.f, 0.f));
	TestEqual(TEXT("Keeps its target mid-glance"), FDANpcGlance::Update(State, Busier, 1.95, Settings), 7);

	TestEqual(TEXT("t=2 glance over"), FDANpcGlance::Update(State, Candidates, 2.0, Settings), INDEX_NONE);
	TestEqual(TEXT("t=6.9 resting"), FDANpcGlance::Update(State, Candidates, 6.9, Settings), INDEX_NONE);
	TestEqual(TEXT("t=7 looks again"), FDANpcGlance::Update(State, Candidates, 7.0, Settings), 7);

	// Walking away mid-glance ends it early (with a little slack past NoticeRange).
	Candidates[0].Distance = 800.f;
	TestEqual(TEXT("Slightly past range: still looking"), FDANpcGlance::Update(State, Candidates, 7.5, Settings), 7);
	Candidates[0].Distance = 1000.f;
	TestEqual(TEXT("Well past range: lets go"), FDANpcGlance::Update(State, Candidates, 7.6, Settings), INDEX_NONE);
	Candidates[0].Distance = 300.f;
	TestEqual(TEXT("Cooldown after letting go"), FDANpcGlance::Update(State, Candidates, 8.0, Settings), INDEX_NONE);

	// Walking behind the NPC mid-glance ends it too.
	FDANpcGlanceState Turning;
	TArray<FDANpcGlanceCandidate> Moving;
	Moving.Emplace(1, 200.f, FDALookAngles(20.f, 0.f));
	TestEqual(TEXT("Starts"), FDANpcGlance::Update(Turning, Moving, 0.0, Settings), 1);
	Moving[0].Angles.Yaw = 130.f;
	TestEqual(TEXT("Behind: lets go"), FDANpcGlance::Update(Turning, Moving, 0.5, Settings), INDEX_NONE);

	// The person leaving the list (logged out, out of relevancy) ends it as well.
	FDANpcGlanceState Gone;
	TestEqual(TEXT("Starts"), FDANpcGlance::Update(Gone, Candidates, 0.0, Settings), 7);
	const TArray<FDANpcGlanceCandidate> NoOne;
	TestEqual(TEXT("Gone: lets go"), FDANpcGlance::Update(Gone, NoOne, 0.5, Settings), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGlanceForcedTest, "DA.Simulation.NpcBody.Glance.GreetingHoldsTheGaze", DANpcGlanceTests::TestFlags)
bool FDANpcGlanceForcedTest::RunTest(const FString& Parameters)
{
	const FDANpcGlanceSettings Settings = DANpcGlanceTests::MakeSettings();
	FDANpcGlanceState State;
	TArray<FDANpcGlanceCandidate> Candidates;
	Candidates.Emplace(1, 100.f, FDALookAngles(0.f, 0.f));
	Candidates.Emplace(2, 400.f, FDALookAngles(40.f, 0.f));

	// Resting after a glance, then the NPC greets player 2: it looks at them at once, cooldown or not.
	TestEqual(TEXT("Glances at the nearest"), FDANpcGlance::Update(State, Candidates, 0.0, Settings), 1);
	TestEqual(TEXT("Glance over"), FDANpcGlance::Update(State, Candidates, 2.0, Settings), INDEX_NONE);
	FDANpcGlance::Force(State, 2, 2.5, 3.f);
	TestEqual(TEXT("Greeted player looked at during the cooldown"), FDANpcGlance::Update(State, Candidates, 2.5, Settings), 2);
	TestEqual(TEXT("Held for the greeting"), FDANpcGlance::Update(State, Candidates, 5.4, Settings), 2);
	TestEqual(TEXT("Greeting over: looks away"), FDANpcGlance::Update(State, Candidates, 5.5, Settings), INDEX_NONE);
	TestEqual(TEXT("Then rests"), FDANpcGlance::Update(State, Candidates, 10.4, Settings), INDEX_NONE);
	TestEqual(TEXT("Then glances again"), FDANpcGlance::Update(State, Candidates, 10.5, Settings), 1);

	// A forced look ends early when the person can't be seen any more.
	FDANpcGlanceState Early;
	FDANpcGlance::Force(Early, 2, 0.0, 3.f);
	TestEqual(TEXT("Forced"), FDANpcGlance::Update(Early, Candidates, 0.0, Settings), 2);
	Candidates[1].Angles.Yaw = 160.f;
	TestEqual(TEXT("Walked behind: lets go"), FDANpcGlance::Update(Early, Candidates, 0.5, Settings), INDEX_NONE);

	FDANpcGlanceState Ignored;
	FDANpcGlance::Force(Ignored, INDEX_NONE, 0.0, 3.f);
	FDANpcGlance::Force(Ignored, 1, 0.0, 0.f);
	TestEqual(TEXT("No key or no time: not forced"), Ignored.ForcedKey, INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDANpcGlanceRandomTest, "DA.Simulation.NpcBody.Glance.RandomRange", DANpcGlanceTests::TestFlags)
bool FDANpcGlanceRandomTest::RunTest(const FString& Parameters)
{
	FDANpcGlanceState A;
	FDANpcGlanceState B;
	A.Roll = B.Roll = 12345u;
	bool bSame = true;
	bool bInRange = true;
	float Lowest = 100.f;
	float Highest = -100.f;
	for (int32 Index = 0; Index < 500; ++Index)
	{
		const float X = FDANpcGlance::RandomRange(A, 1.5f, 3.5f);
		bSame &= X == FDANpcGlance::RandomRange(B, 1.5f, 3.5f);
		bInRange &= X >= 1.5f && X <= 3.5f;
		Lowest = FMath::Min(Lowest, X);
		Highest = FMath::Max(Highest, X);
	}
	TestTrue(TEXT("Same roll, same numbers"), bSame);
	TestTrue(TEXT("Always in range"), bInRange);
	TestTrue(TEXT("Spread over the range"), Lowest < 1.7f && Highest > 3.3f);
	TestEqual(TEXT("Max below Min: Min"), FDANpcGlance::RandomRange(A, 4.f, 2.f), 4.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
