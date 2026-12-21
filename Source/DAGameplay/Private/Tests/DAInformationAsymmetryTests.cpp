// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "World/DAInformationAsymmetry.h"
#include "Math/RandomStream.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADisguiseAndSuspicionTest, "DA.Gameplay.InformationAsymmetry.DisguiseAndSuspicion",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDADisguiseAndSuspicionTest::RunTest(const FString& Parameters)
{
	const FName TrueFaction("Faction_EmberCrown");
	const FName DisguiseFaction("Faction_IronVow");

	FDADisguiseState State;
	FDAInformationAsymmetryLogic::EquipDisguise(State, DisguiseFaction);
	TestEqual(TEXT("Disguised perceived faction matches tabard"),
		FDAInformationAsymmetryLogic::GetPerceivedFaction(State, TrueFaction), DisguiseFaction);

	TestFalse(TEXT("Partial suspicion does not blow disguise"), FDAInformationAsymmetryLogic::AddSuspicion(State, 0.5f));
	TestTrue(TEXT("Full suspicion blows disguise"), FDAInformationAsymmetryLogic::AddSuspicion(State, 0.6f));
	TestEqual(TEXT("Blown disguise reveals true faction"),
		FDAInformationAsymmetryLogic::GetPerceivedFaction(State, TrueFaction), TrueFaction);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAForgedWritInspectionTest, "DA.Gameplay.InformationAsymmetry.ForgedWritInspection",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAForgedWritInspectionTest::RunTest(const FString& Parameters)
{
	FDAForgedWrit HighQualityWrit;
	HighQualityWrit.IssuingFactionId = FName("Faction_EmberCrown");
	HighQualityWrit.ForgeryQuality = 20;
	HighQualityWrit.UsesRemaining = 1;

	FRandomStream PassStream(5);
	TestTrue(TEXT("High-quality writ passes DC 10 inspection"),
		FDAInformationAsymmetryLogic::InspectWrit(HighQualityWrit, 10, PassStream));
	TestEqual(TEXT("Successful inspection consumes 1 use"), HighQualityWrit.UsesRemaining, 0);
	TestFalse(TEXT("Exhausted writ cannot be reused"),
		FDAInformationAsymmetryLogic::InspectWrit(HighQualityWrit, 10, PassStream));

	FDAForgedWrit PoorWrit;
	PoorWrit.ForgeryQuality = 0;
	PoorWrit.UsesRemaining = 2;
	FRandomStream FailStream(3);
	TestFalse(TEXT("Poor writ fails DC 30 inspection"),
		FDAInformationAsymmetryLogic::InspectWrit(PoorWrit, 30, FailStream));
	TestTrue(TEXT("Failed inspection confiscates writ"), PoorWrit.bConfiscated);
	TestEqual(TEXT("Confiscated writ has 0 uses remaining"), PoorWrit.UsesRemaining, 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDARumoursAndSmugglingTest, "DA.Gameplay.InformationAsymmetry.PlantedRumoursAndSmuggling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDARumoursAndSmugglingTest::RunTest(const FString& Parameters)
{
	TArray<FDAPlantedRumour> Rumours;
	Rumours.Add({ FName("Region_Heartvale"), FName("Faction_IronVow"), TEXT("Patrols pulled east"), 0.8f, 10.0 });
	Rumours.Add({ FName("Region_Heartvale"), FName("Faction_EmberCrown"), TEXT("Gate toll raised"), 0.7f, 30.0 });
	FDAInformationAsymmetryLogic::PruneExpiredRumours(Rumours, 15.0);
	TestEqual(TEXT("Expired rumour is pruned"), Rumours.Num(), 1);
	TestEqual(TEXT("Remaining rumour expires at 30h"), Rumours[0].ExpiresAtSimHours, 30.0);

	FRandomStream PassStream(11);
	const FDASmuggleAttemptResult Passed = FDAInformationAsymmetryLogic::EvaluateGateSmuggle(
		20, 5, 100, 12, PassStream);
	TestTrue(TEXT("High concealment passes low DC gate check"), Passed.bPassed);
	TestEqual(TEXT("Passed smuggle avoids base toll"), Passed.TollAvoided, static_cast<int64>(12));
	TestEqual(TEXT("Passed smuggle owes no fine"), Passed.FineOwed, static_cast<int64>(0));

	FRandomStream FailStream(12);
	const FDASmuggleAttemptResult Failed = FDAInformationAsymmetryLogic::EvaluateGateSmuggle(
		-5, 30, 100, 12, FailStream);
	TestFalse(TEXT("Low concealment fails high DC gate check"), Failed.bPassed);
	TestEqual(TEXT("Caught contraband owes half contraband value fine"), Failed.FineOwed, static_cast<int64>(50));
	return true;
}

#endif
