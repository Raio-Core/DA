// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The rules behind Project Settings > DarkAge Performance. Run: Automation RunTests DA.Gameplay.Performance

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Performance/DAPerformanceSettings.h"

namespace DAPerformanceTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPerformanceSleepTest, "DA.Gameplay.Performance.Sleep", DAPerformanceTests::Flags)
bool FDAPerformanceSleepTest::RunTest(const FString& Parameters)
{
	FDAEnemyPerformance Rules;
	Rules.SleepDistance = 14000.f;
	Rules.WakeDistance = 12500.f;
	const auto Far = [&Rules](bool bAsleep, double Distance) { return FDAPerformanceRules::FarEnoughToSleep(Rules, bAsleep, Distance * Distance); };

	TestFalse(TEXT("Awake stays awake near a player"), Far(false, 3000.0));
	TestFalse(TEXT("Awake stays awake between the two distances"), Far(false, 13000.0));
	TestTrue(TEXT("Asleep stays asleep between the two distances"), Far(true, 13000.0));
	TestTrue(TEXT("Far away falls asleep"), Far(false, 15000.0));
	TestFalse(TEXT("A player inside the wake distance wakes it"), Far(true, 12000.0));
	TestTrue(TEXT("Nobody online: everything sleeps"), FDAPerformanceRules::FarEnoughToSleep(Rules, false, TNumericLimits<double>::Max()));

	Rules.SleepDistance = 5000.f;
	TestFalse(TEXT("A sleep distance set below the wake distance does not flicker"), Far(false, 12000.0));

	Rules.bSleepWhenFar = false;
	TestFalse(TEXT("Switched off, nothing sleeps"), Far(true, 90000.0));

	const FDAEnemyPerformance Defaults;
	TestTrue(TEXT("Defaults: awake before players are sent it"), Defaults.WakeDistance >= Defaults.NetCullDistance);
	TestTrue(TEXT("Defaults: sleep is farther than wake"), Defaults.SleepDistance > Defaults.WakeDistance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPerformanceTownAnimalSleepTest, "DA.Gameplay.Performance.TownAnimalSleep", DAPerformanceTests::Flags)
bool FDAPerformanceTownAnimalSleepTest::RunTest(const FString& Parameters)
{
	FDATownAnimalPerformance Rules;
	Rules.SleepDistance = 10000.f;
	Rules.WakeDistance = 9500.f;
	const auto Far = [&Rules](bool bAsleep, double Distance) { return FDAPerformanceRules::FarEnoughToSleep(Rules, bAsleep, Distance * Distance); };

	TestFalse(TEXT("Awake near a player"), Far(false, 2000.0));
	TestFalse(TEXT("Awake stays awake between the two distances"), Far(false, 9800.0));
	TestTrue(TEXT("Asleep stays asleep between the two distances"), Far(true, 9800.0));
	TestTrue(TEXT("Past 100 m it falls asleep"), Far(false, 10100.0));
	TestFalse(TEXT("A player inside the wake distance wakes it"), Far(true, 9400.0));
	TestTrue(TEXT("Nobody online: everything sleeps"), FDAPerformanceRules::FarEnoughToSleep(Rules, false, TNumericLimits<double>::Max()));

	Rules.bSleepWhenFar = false;
	TestFalse(TEXT("Switched off, nothing sleeps"), Far(true, 90000.0));

	const FDATownAnimalPerformance Defaults;
	TestTrue(TEXT("Defaults: sleep is farther than wake"), Defaults.SleepDistance > Defaults.WakeDistance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPerformanceSunTest, "DA.Gameplay.Performance.SunSteps", DAPerformanceTests::Flags)
bool FDAPerformanceSunTest::RunTest(const FString& Parameters)
{
	const FRotator Now(-40.f, 90.f, 0.f);
	TestFalse(TEXT("A hair's turn waits"), FDAPerformanceRules::ShouldTurnSun(Now, FRotator(-40.1f, 90.f, 0.f), 0.25f));
	TestTrue(TEXT("A full step turns"), FDAPerformanceRules::ShouldTurnSun(Now, FRotator(-40.5f, 90.f, 0.f), 0.25f));
	TestTrue(TEXT("Step 0 follows closely"), FDAPerformanceRules::ShouldTurnSun(Now, FRotator(-40.1f, 90.f, 0.f), 0.f));
	TestFalse(TEXT("Straight overhead, yaw alone changes nothing"),
		FDAPerformanceRules::ShouldTurnSun(FRotator(-90.f, 0.f, 0.f), FRotator(-90.f, 120.f, 0.f), 0.25f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPerformanceMinimapTest, "DA.Gameplay.Performance.MinimapPicture", DAPerformanceTests::Flags)
bool FDAPerformanceMinimapTest::RunTest(const FString& Parameters)
{
	FDAMinimapPerformance Rules;
	FDAPerformanceRules::FMinimapView Last;
	Last.WidthCm = 30000.0;
	Last.HeadingDegrees = 359.9;
	FDAPerformanceRules::FMinimapView Wanted = Last;
	const auto Needs = [&](float Seconds) { return FDAPerformanceRules::NeedsMinimapPicture(Rules, Last, Wanted, Seconds, 0.1f); };

	TestFalse(TEXT("Standing still needs none"), Needs(1.f));
	TestTrue(TEXT("Standing still refreshes in the end"), Needs(Rules.StandingInterval));

	Wanted.HeadingDegrees = 0.1;
	TestFalse(TEXT("A tiny turn across north needs none"), Needs(1.f));
	Wanted.HeadingDegrees = 5.0;
	TestTrue(TEXT("A real turn follows the base interval"), Needs(0.1f));
	TestFalse(TEXT("Never faster than the base interval"), Needs(0.05f));

	Wanted = Last;
	Wanted.Centre.X = 200.0;
	TestFalse(TEXT("Walking waits for the moving interval"), Needs(0.2f));
	TestTrue(TEXT("Walking then takes one"), Needs(0.3f));
	Wanted.Centre.X = 500.0;
	TestTrue(TEXT("Too far off centre does not wait"), Needs(0.2f));

	Wanted = Last;
	Wanted.WidthCm = 60000.0;
	TestTrue(TEXT("Zooming follows the base interval"), Needs(0.1f));

	Wanted = Last;
	Rules.bOnlyWhenChanged = false;
	TestTrue(TEXT("Switched off, every interval takes one"), Needs(0.1f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAPerformanceGroundCoverTest, "DA.Gameplay.Performance.GroundCover", DAPerformanceTests::Flags)
bool FDAPerformanceGroundCoverTest::RunTest(const FString& Parameters)
{
	const FDASceneryPerformance Rules;
	// Draw distances as dress_world.py and start_town_layout.py set them.
	TestTrue(TEXT("World grass"), FDAPerformanceRules::IsGroundCover(Rules, false, 9000.f));
	TestTrue(TEXT("Starting town grass"), FDAPerformanceRules::IsGroundCover(Rules, false, 20000.f));
	TestFalse(TEXT("Bushes keep their shadows"), FDAPerformanceRules::IsGroundCover(Rules, false, 40000.f));
	TestFalse(TEXT("Anything solid is not ground cover"), FDAPerformanceRules::IsGroundCover(Rules, true, 9000.f));
	TestFalse(TEXT("Unlimited scenery (water) is not ground cover"), FDAPerformanceRules::IsGroundCover(Rules, false, 0.f));
	return true;
}

#endif
