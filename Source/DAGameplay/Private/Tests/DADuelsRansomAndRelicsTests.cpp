// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "World/DADuelsRansomAndRelics.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAChampionDuelsTest, "DA.Gameplay.World.ChampionDuels",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAChampionDuelsTest::RunTest(const FString& Parameters)
{
	FDAChampionDuel Duel;
	Duel.DuelId = 1;
	Duel.ChallengerName = TEXT("Aldric");
	Duel.DefenderName = TEXT("Vane");
	Duel.StakeCoin = 50;

	int64 Pot = 0;
	TestFalse(TEXT("Unaccepted duel cannot resolve"),
		FDADuelsRansomAndRelicsLogic::ResolveDuel(Duel, TEXT("Aldric"), Pot));
	TestFalse(TEXT("Non-defender cannot accept"),
		FDADuelsRansomAndRelicsLogic::AcceptDuel(Duel, TEXT("Aldric")));
	TestTrue(TEXT("Defender accepts duel"),
		FDADuelsRansomAndRelicsLogic::AcceptDuel(Duel, TEXT("Vane")));
	TestFalse(TEXT("Outsider cannot win duel"),
		FDADuelsRansomAndRelicsLogic::ResolveDuel(Duel, TEXT("Outsider"), Pot));
	TestTrue(TEXT("Challenger wins duel"),
		FDADuelsRansomAndRelicsLogic::ResolveDuel(Duel, TEXT("Aldric"), Pot));
	TestEqual(TEXT("Winner takes 2x stake pot"), Pot, static_cast<int64>(100));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACaptureAndRansomTest, "DA.Gameplay.World.CaptureAndRansom",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDACaptureAndRansomTest::RunTest(const FString& Parameters)
{
	FDACaptiveRecord Record;
	Record.CaptiveId = 1;
	Record.CaptorName = TEXT("Raider");
	Record.PrisonerName = TEXT("Mira");
	Record.RansomCoin = 40;
	Record.ExpiresAtSimHours = 12.0;

	TestFalse(TEXT("Underpaid ransom does not release"),
		FDADuelsRansomAndRelicsLogic::PayRansom(Record, 20));
	TestTrue(TEXT("Full ransom releases prisoner"),
		FDADuelsRansomAndRelicsLogic::PayRansom(Record, 40));

	FDACaptiveRecord Expired;
	Expired.ExpiresAtSimHours = 10.0;
	TestFalse(TEXT("Not expired before deadline"),
		FDADuelsRansomAndRelicsLogic::CheckEscapeOrExpiry(Expired, 9.5));
	TestTrue(TEXT("Auto-released at expiry"),
		FDADuelsRansomAndRelicsLogic::CheckEscapeOrExpiry(Expired, 10.0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAContestedRelicSitesTest, "DA.Gameplay.World.ContestedRelicSites",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDAContestedRelicSitesTest::RunTest(const FString& Parameters)
{
	const FName Ember("Faction_EmberCrown");
	const FName Iron("Faction_IronVow");

	FDAContestedRelicSite Site;
	Site.SiteId = FName("Relic_AshenBarrow");

	FDADuelsRansomAndRelicsLogic::StepRelicCapture(Site, Ember, 0.8f);
	TestEqual(TEXT("EmberCrown holds site"), Site.ControllingFactionId, Ember);
	TestTrue(TEXT("Progress is 0.8"), FMath::IsNearlyEqual(Site.CaptureProgress, 0.8f, 0.001f));

	FDADuelsRansomAndRelicsLogic::StepRelicCapture(Site, Iron, 1.0f);
	TestEqual(TEXT("IronVow flips site after neutralizing 0.8"), Site.ControllingFactionId, Iron);
	TestTrue(TEXT("Progress is 0.2"), FMath::IsNearlyEqual(Site.CaptureProgress, 0.2f, 0.001f));
	return true;
}

#endif
