// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Helping a downed player up. Run: Window > Test Automation, filter "DA.Gameplay.Combat.Revive".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/DACombatTuning.h"
#include "Combat/DAReviveRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAReviveContinueTest, "DA.Gameplay.Combat.Revive.Interruptions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FDAReviveContinueTest::RunTest(const FString& Parameters)
{
	FDAReviveCheck Fine;
	Fine.HelperHealth = 80.f;
	Fine.HelperHealthBefore = 80.f;
	Fine.Distance = 150.f;
	Fine.MaxDistance = 300.f;
	TestTrue(TEXT("Standing close and unhurt carries on"), FDAReviveRules::ShouldContinue(Fine));

	FDAReviveCheck Healed = Fine;
	Healed.HelperHealth = 90.f;
	TestTrue(TEXT("Gaining health is fine"), FDAReviveRules::ShouldContinue(Healed));

	FDAReviveCheck Hit = Fine;
	Hit.HelperHealth = 79.f;
	TestFalse(TEXT("Being hit stops it"), FDAReviveRules::ShouldContinue(Hit));

	FDAReviveCheck Far = Fine;
	Far.Distance = 301.f;
	TestFalse(TEXT("Walking off stops it"), FDAReviveRules::ShouldContinue(Far));

	FDAReviveCheck Busy = Fine;
	Busy.bHelperBusy = true;
	TestFalse(TEXT("Doing something else stops it"), FDAReviveRules::ShouldContinue(Busy));

	FDAReviveCheck Gone = Fine;
	Gone.bVictimStillDowned = false;
	TestFalse(TEXT("Nobody left to help"), FDAReviveRules::ShouldContinue(Gone));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAReviveProgressTest, "DA.Gameplay.Combat.Revive.Progress",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
bool FDAReviveProgressTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Starts at 0"), FDAReviveRules::ProgressPercent(0.f, 4.f), 0);
	TestEqual(TEXT("Halfway"), FDAReviveRules::ProgressPercent(2.f, 4.f), 50);
	TestEqual(TEXT("Never says 100 early"), FDAReviveRules::ProgressPercent(3.999f, 4.f), 99);
	TestEqual(TEXT("Done"), FDAReviveRules::ProgressPercent(4.f, 4.f), 100);
	TestEqual(TEXT("No duration is instant"), FDAReviveRules::ProgressPercent(0.f, 0.f), 100);

	const FDACombatTuningSettings Tuning;
	TestTrue(TEXT("A revive fits inside the bleedout"), Tuning.ReviveDurationSeconds < Tuning.DownedDurationSeconds);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
