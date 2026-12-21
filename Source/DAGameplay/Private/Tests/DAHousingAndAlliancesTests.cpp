// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "World/DAHousingAndAlliances.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUncappedMasteryTest, "DA.Gameplay.Skills.UncappedMasteryAndRust",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAUncappedMasteryTest::RunTest(const FString& Parameters)
{
	const float Floor = FDAProgressionAndSocialLogic::ComputeUncappedEffectivePower(100.f, 100.f);
	const float Grandmaster = FDAProgressionAndSocialLogic::ComputeUncappedEffectivePower(200.f, 100.f);
	TestEqual(TEXT("At floor power equals 100"), Floor, 100.f);
	TestTrue(TEXT("Uncapped 200 yields logarithmic boost without doubling"), Grandmaster > 125.f && Grandmaster < 145.f);

	const float Rusted = FDAProgressionAndSocialLogic::ApplyMuscleMemoryRust(150.f, 14.f, 100.f);
	TestTrue(TEXT("Rust reduces excess above comfort floor"), Rusted < 150.f && Rusted >= 100.f);
	TestEqual(TEXT("Skill never rusts below comfort floor"),
		FDAProgressionAndSocialLogic::ApplyMuscleMemoryRust(100.f, 365.f, 100.f), 100.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAHousingAndAlliancesTest, "DA.Gameplay.World.HousingAndGuildAlliances",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAHousingAndAlliancesTest::RunTest(const FString& Parameters)
{
	FDAHousingPlot Plot;
	Plot.PlotId = FName("Plot_Oakcross_01");
	Plot.MaxFurniture = 5;
	Plot.WeeklyUpkeepCoin = 25;

	TestTrue(TEXT("Player claims open plot"), FDAProgressionAndSocialLogic::ClaimPlot(Plot, TEXT("Aldric")));
	TestFalse(TEXT("Second player cannot steal claimed plot"), FDAProgressionAndSocialLogic::ClaimPlot(Plot, TEXT("Mira")));
	TestTrue(TEXT("Places 5 furniture items up to cap"), FDAProgressionAndSocialLogic::PlaceFurniture(Plot, 5));
	TestFalse(TEXT("Cannot exceed furniture cap"), FDAProgressionAndSocialLogic::PlaceFurniture(Plot, 1));

	TestFalse(TEXT("First missed upkeep keeps plot"), FDAProgressionAndSocialLogic::ProcessWeeklyUpkeep(Plot, 0));
	TestEqual(TEXT("Owner retained after 1 miss"), Plot.OwnerName, FString(TEXT("Aldric")));
	TestFalse(TEXT("Second missed upkeep forecloses plot"), FDAProgressionAndSocialLogic::ProcessWeeklyUpkeep(Plot, 0));
	TestTrue(TEXT("Foreclosed plot has no owner"), Plot.OwnerName.IsEmpty());

	FDAGuildAlliance Alliance;
	Alliance.AllianceId = FName("Alliance_North");
	TestTrue(TEXT("Guild 1 joins (120)"), FDAProgressionAndSocialLogic::TryJoinAlliance(Alliance, FName("G1"), 120));
	TestTrue(TEXT("Guild 2 joins (120)"), FDAProgressionAndSocialLogic::TryJoinAlliance(Alliance, FName("G2"), 120));
	TestFalse(TEXT("Guild 3 with 80 exceeds 300 cap"), FDAProgressionAndSocialLogic::TryJoinAlliance(Alliance, FName("G3"), 80));
	TestTrue(TEXT("Guild 3 with 60 fits 300 cap"), FDAProgressionAndSocialLogic::TryJoinAlliance(Alliance, FName("G3"), 60));
	TestFalse(TEXT("Guild 4 exceeds 3-guild cap"), FDAProgressionAndSocialLogic::TryJoinAlliance(Alliance, FName("G4"), 1));
	return true;
}

#endif
