// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "World/DACausalEcology.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACausalEcologyPreyRaidTest, "DA.Simulation.Ecology.OverhuntingShiftsWolfRaids",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDACausalEcologyPreyRaidTest::RunTest(const FString& Parameters)
{
	FDARegionEcology Eco;
	Eco.RegionId = FName("Region_Heartvale");
	Eco.PredatorPressure = 0.8f;
	TestEqual(TEXT("Healthy prey has zero wolf raid risk"), FDACausalEcologyLogic::ComputeWolfRaidRisk(Eco), 0.f);

	FDACausalEcologyLogic::RecordPreyHunted(Eco, 0.8f);
	const float RaidRisk = FDACausalEcologyLogic::ComputeWolfRaidRisk(Eco);
	TestTrue(TEXT("Overhunting prey raises wolf raid risk above 0.5"), RaidRisk > 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACausalEcologyRootrotAshTest, "DA.Simulation.Ecology.RootrotAshAndPartialBurn",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDACausalEcologyRootrotAshTest::RunTest(const FString& Parameters)
{
	FDARegionEcology Eco;
	Eco.RegionId = FName("Region_Sundered");
	FDACausalEcologyLogic::RecordRootrotSpread(Eco, 0.6f);
	TestTrue(TEXT("Rootrot load increased"), Eco.RootrotLoad >= 0.59f);

	// Partial burn: leaves suckers that rebound on StepDays, while boosting ash fertility.
	FDACausalEcologyLogic::RecordRootrotBurned(Eco, 0.4f, false);
	const float AfterPartialBurn = Eco.RootrotLoad;
	TestTrue(TEXT("Ash boosts herb yield multiplier above 1.2x"),
		FDACausalEcologyLogic::ComputeHerbYieldMultiplier(Eco) > 1.2f);
	TestTrue(TEXT("Partial burn schedules sucker rebound"), Eco.PendingSuckerRebound > 0.f);

	FDACausalEcologyLogic::StepDays(Eco, 1.0f);
	TestTrue(TEXT("Rootrot rebounds from partial burn suckers"), Eco.RootrotLoad > AfterPartialBurn);

	// Complete burn clears suckers.
	FDACausalEcologyLogic::RecordRootrotBurned(Eco, Eco.RootrotLoad, true);
	TestEqual(TEXT("Complete burn clears sucker rebound"), Eco.PendingSuckerRebound, 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACausalEcologyMigrationTest, "DA.Simulation.Ecology.FouledWellMigration",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDACausalEcologyMigrationTest::RunTest(const FString& Parameters)
{
	FDARegionEcology Eco;
	Eco.RegionId = FName("Region_Oakcross");
	TestEqual(TEXT("Healthy well has zero migration pressure"), FDACausalEcologyLogic::ComputeMigrationPressure(Eco), 0.f);

	FDACausalEcologyLogic::RecordWellFouled(Eco, 0.7f);
	TestTrue(TEXT("Fouled well drives high migration pressure"), FDACausalEcologyLogic::ComputeMigrationPressure(Eco) > 0.5f);

	FDACausalEcologyLogic::RecordWellCleansed(Eco, 0.7f);
	TestEqual(TEXT("Cleansed well restores zero migration pressure"), FDACausalEcologyLogic::ComputeMigrationPressure(Eco), 0.f);
	return true;
}

#endif
