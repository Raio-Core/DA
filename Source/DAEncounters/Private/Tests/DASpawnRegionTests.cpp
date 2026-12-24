// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// When enemy regions fill and empty. Run: Automation RunTests DA.Encounters.SpawnRegions

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Enemies/DASpawnRegionRules.h"
#include "Performance/DAPerformanceSettings.h"

namespace DASpawnRegionTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDASpawnRegionView At(double Distance)
	{
		FDASpawnRegionView View;
		View.PlayerDistance = Distance;
		return View;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASpawnRegionApproachTest, "DA.Encounters.SpawnRegions.Approach", DASpawnRegionTests::Flags)
bool FDASpawnRegionApproachTest::RunTest(const FString& Parameters)
{
	using namespace DASpawnRegionTests;
	const FDARegionSpawnPerformance Rules;
	FDASpawnRegionView Region; // Nobody online.
	const auto Step = [&](double Now) { FDASpawnRegionRules::Update(Rules, true, Now, MakeArrayView(&Region, 1)); return Region.bSpawned; };

	TestFalse(TEXT("Nobody online: empty"), Step(100.0));
	Region.PlayerDistance = 25100.0;
	TestFalse(TEXT("Just out of range: empty"), Step(101.0));
	Region.PlayerDistance = 24900.0;
	TestTrue(TEXT("In range: filled"), Step(102.0));
	Region.PlayerDistance = 40000.0;
	TestTrue(TEXT("Just left: still there"), Step(103.0));
	TestTrue(TEXT("Still there before the delay is over"), Step(131.0));
	Region.PlayerDistance = 20000.0;
	TestTrue(TEXT("Came back in time"), Step(131.5));
	Region.PlayerDistance = 40000.0;
	TestTrue(TEXT("Coming back starts the delay again"), Step(160.0));
	Region.bEnemyNearPlayer = true;
	TestTrue(TEXT("Kept while an enemy that strayed is in sight"), Step(500.0));
	Region.bEnemyNearPlayer = false;
	TestTrue(TEXT("Then the delay runs"), Step(529.0));
	TestFalse(TEXT("Emptied after the delay"), Step(530.0));

	Region.bAlwaysSpawned = true;
	TestTrue(TEXT("Always spawned needs nobody"), Step(531.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASpawnRegionLimitTest, "DA.Encounters.SpawnRegions.Limit", DASpawnRegionTests::Flags)
bool FDASpawnRegionLimitTest::RunTest(const FString& Parameters)
{
	using namespace DASpawnRegionTests;
	FDARegionSpawnPerformance Rules;
	Rules.MaxSpawnedRegions = 2;
	TArray<FDASpawnRegionView> Regions = { At(20000.0), At(5000.0), At(10000.0) };
	const auto Step = [&](double Now) { FDASpawnRegionRules::Update(Rules, true, Now, Regions); };

	Step(100.0);
	TestTrue(TEXT("The two nearest are filled"), Regions[1].bSpawned && Regions[2].bSpawned);
	TestFalse(TEXT("The farthest waits"), Regions[0].bSpawned);

	Regions[0].PlayerDistance = 0.0;
	Step(101.0);
	TestFalse(TEXT("Nobody's region is emptied for a nearer one"), Regions[0].bSpawned);

	Regions[1].PlayerDistance = 90000.0;
	Step(102.0);
	TestTrue(TEXT("One that players left makes room at once"), Regions[0].bSpawned && !Regions[1].bSpawned && Regions[2].bSpawned);

	Regions[1].bAlwaysSpawned = true;
	Step(103.0);
	TestTrue(TEXT("Always spawned does not count"), Regions[0].bSpawned && Regions[1].bSpawned && Regions[2].bSpawned);

	Regions[1].bAlwaysSpawned = false;
	Regions[1].PlayerDistance = 5000.0;
	Regions[1].bSpawned = false;
	Rules.MaxSpawnedRegions = 0;
	Step(104.0);
	TestTrue(TEXT("0 is no limit"), Regions[0].bSpawned && Regions[1].bSpawned && Regions[2].bSpawned);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASpawnRegionSwitchTest, "DA.Encounters.SpawnRegions.Switches", DASpawnRegionTests::Flags)
bool FDASpawnRegionSwitchTest::RunTest(const FString& Parameters)
{
	using namespace DASpawnRegionTests;
	FDARegionSpawnPerformance Rules;
	Rules.MaxSpawnedRegions = 1;
	TArray<FDASpawnRegionView> Regions = { At(900000.0), At(900000.0) };
	FDASpawnRegionRules::Update(Rules, false, 1.0, Regions);
	TestTrue(TEXT("da.Perf.Enabled 0 fills everything"), Regions[0].bSpawned && Regions[1].bSpawned);

	Regions = { At(900000.0), At(900000.0) };
	Rules.bSpawnOnApproach = false;
	FDASpawnRegionRules::Update(Rules, true, 1.0, Regions);
	TestTrue(TEXT("So does switching it off"), Regions[0].bSpawned && Regions[1].bSpawned);

	const FDARegionSpawnPerformance Defaults;
	const FDAEnemyPerformance Enemies;
	TestTrue(TEXT("Defaults: enemies appear out of sight, asleep"),
		Defaults.SpawnDistance > Enemies.SleepDistance && Defaults.SpawnDistance > Enemies.NetCullDistance);
	return true;
}

#endif
