// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the combat HUD's pure helpers. No world or widget is needed.
// Run: Window > Test Automation, filter "DA.UI.Hud", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.UI.Hud;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIHudLogic.h"
#include "DAUIRoot.h"

namespace DAUIHudTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIHudFractionTest, "DA.UI.Hud.BarFraction", DAUIHudTests::TestFlags)
bool FDAUIHudFractionTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("half"), DAUIHudLogic::Fraction(50.f, 100.f), 0.5f);
	TestEqual(TEXT("full"), DAUIHudLogic::Fraction(100.f, 100.f), 1.f);
	TestEqual(TEXT("over max clamps"), DAUIHudLogic::Fraction(150.f, 100.f), 1.f);
	TestEqual(TEXT("negative clamps"), DAUIHudLogic::Fraction(-5.f, 100.f), 0.f);
	TestEqual(TEXT("zero max is empty"), DAUIHudLogic::Fraction(10.f, 0.f), 0.f);
	TestEqual(TEXT("negative max is empty"), DAUIHudLogic::Fraction(10.f, -10.f), 0.f);
	TestEqual(TEXT("NaN current is empty"), DAUIHudLogic::Fraction(NAN, 100.f), 0.f);
	TestEqual(TEXT("NaN max is empty"), DAUIHudLogic::Fraction(10.f, NAN), 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIHudShieldTest, "DA.UI.Hud.ShieldDurability", DAUIHudTests::TestFlags)
bool FDAUIHudShieldTest::RunTest(const FString& Parameters)
{
	using EVisibility = EDAShieldHudVisibility;
	TestFalse(TEXT("half is fine"), DAUIHudLogic::IsShieldLow(50, 100, 0.35f));
	TestTrue(TEXT("a third is low"), DAUIHudLogic::IsShieldLow(33, 100, 0.35f));
	TestTrue(TEXT("broken is low"), DAUIHudLogic::IsShieldLow(0, 100, 0.35f));
	TestFalse(TEXT("no shield is never low"), DAUIHudLogic::IsShieldLow(0, 0, 0.35f));

	TestFalse(TEXT("no shield, no bar"), DAUIHudLogic::ShowShieldDurability(EVisibility::WhileCarried, 0, true, false));
	TestTrue(TEXT("carried"), DAUIHudLogic::ShowShieldDurability(EVisibility::WhileCarried, 100, false, false));
	TestFalse(TEXT("switched off"), DAUIHudLogic::ShowShieldDurability(EVisibility::Never, 100, true, true));
	TestFalse(TEXT("guard down"), DAUIHudLogic::ShowShieldDurability(EVisibility::WhileGuarding, 100, false, true));
	TestTrue(TEXT("guard up"), DAUIHudLogic::ShowShieldDurability(EVisibility::WhileGuarding, 100, true, false));
	TestTrue(TEXT("guard down but low"), DAUIHudLogic::ShowShieldDurability(EVisibility::WhileGuardingOrLow, 100, false, true));
	TestFalse(TEXT("guard down and sound"), DAUIHudLogic::ShowShieldDurability(EVisibility::WhileGuardingOrLow, 100, false, false));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIHudDodgeTest, "DA.UI.Hud.DodgeState", DAUIHudTests::TestFlags)
bool FDAUIHudDodgeTest::RunTest(const FString& Parameters)
{
	using EDodgeState = DAUIHudLogic::EDodgeState;
	TestTrue(TEXT("idle"), DAUIHudLogic::ResolveDodgeState(false, false) == EDodgeState::Ready);
	TestTrue(TEXT("start-up or recovery"), DAUIHudLogic::ResolveDodgeState(false, true) == EDodgeState::Dodging);
	TestTrue(TEXT("waiting for the next one"), DAUIHudLogic::ResolveDodgeState(false, false, 0.3f) == EDodgeState::Cooldown);
	TestTrue(TEXT("the roll shows before its cooldown"), DAUIHudLogic::ResolveDodgeState(false, true, 0.6f) == EDodgeState::Dodging);
	TestTrue(TEXT("i-frames"), DAUIHudLogic::ResolveDodgeState(true, true) == EDodgeState::Invulnerable);
	TestTrue(TEXT("i-frames win even if the dodging tag lags"), DAUIHudLogic::ResolveDodgeState(true, false) == EDodgeState::Invulnerable);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIHudCombatStatusTest, "DA.UI.Hud.CombatStatusPriority", DAUIHudTests::TestFlags)
bool FDAUIHudCombatStatusTest::RunTest(const FString& Parameters)
{
	using ECombatStatus = DAUIHudLogic::ECombatStatus;
	TestTrue(TEXT("Dead wins over all"),
		DAUIHudLogic::ResolveCombatStatus(true, true, true, true, true, true, true) == ECombatStatus::Dead);
	TestTrue(TEXT("Downed wins over posture broken"),
		DAUIHudLogic::ResolveCombatStatus(false, true, true, false, false, false, false) == ECombatStatus::Downed);
	TestTrue(TEXT("Parry wins over block"),
		DAUIHudLogic::ResolveCombatStatus(false, false, false, true, true, false, false) == ECombatStatus::Parrying);
	TestTrue(TEXT("Healing reported when active"),
		DAUIHudLogic::ResolveCombatStatus(false, false, false, false, false, true, false) == ECombatStatus::Healing);
	TestTrue(TEXT("Staggered outranks the parry window"),
		DAUIHudLogic::ResolveCombatStatus(false, false, false, true, true, false, false, true) == ECombatStatus::Staggered);
	TestTrue(TEXT("Broken posture outranks staggered"),
		DAUIHudLogic::ResolveCombatStatus(false, false, true, false, false, false, false, true) == ECombatStatus::PostureBroken);
	TestTrue(TEXT("A broken guard outranks guarding"),
		DAUIHudLogic::ResolveCombatStatus(false, false, false, false, true, false, false, false, true) == ECombatStatus::GuardBroken);
	TestFalse(TEXT("Parry label non-empty"), DAUIHudLogic::CombatStatusText(ECombatStatus::Parrying).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIRootPanelRosterTest, "DA.UI.Root.FullPanelRoster", DAUIHudTests::TestFlags)
bool FDAUIRootPanelRosterTest::RunTest(const FString& Parameters)
{
	const UDAUIRoot* RootCDO = GetDefault<UDAUIRoot>();
	TestNotNull(TEXT("DAUIRoot CDO exists"), RootCDO);
	if (RootCDO)
	{
		TestEqual(TEXT("Full-featured root has 10 screens"), RootCDO->PanelClasses.Num(), 10);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIHudWorldClockTest, "DA.UI.Hud.WorldClockFormat", DAUIHudTests::TestFlags)
bool FDAUIHudWorldClockTest::RunTest(const FString& Parameters)
{
	const FString Formatted = DAUIHudLogic::FormatWorldClock(
		3, EDASeason::Autumn, 17.5f, EDADayPhase::Dusk, EDAWeatherState::Rain).ToString();
	TestTrue(TEXT("Includes Day 3"), Formatted.Contains(TEXT("Day 3")));
	TestTrue(TEXT("Includes Autumn"), Formatted.Contains(TEXT("Autumn")));
	TestTrue(TEXT("Includes 17:30"), Formatted.Contains(TEXT("17:30")));
	TestTrue(TEXT("Includes Rain"), Formatted.Contains(TEXT("Rain")));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIHudTrailingBarTest, "DA.UI.Hud.TrailingBar", DAUIHudTests::TestFlags)
bool FDAUIHudTrailingBarTest::RunTest(const FString& Parameters)
{
	DAUIHudLogic::FDATrailingBarState State;
	// Drop from 1.0 to 0.4 holds during HoldSeconds (0.25s)
	TestTrue(TEXT("Holds on initial hit"), FMath::IsNearlyEqual(DAUIHudLogic::StepTrailingBar(State, 0.4f, 0.10f, 0.25f, 1.0f), 1.0f, 0.001f));
	TestTrue(TEXT("Still holding at 0.20s"), FMath::IsNearlyEqual(DAUIHudLogic::StepTrailingBar(State, 0.4f, 0.10f, 0.25f, 1.0f), 1.0f, 0.001f));
	// Next 0.25s consumes remaining 0.05s hold + drains 0.20s * 1.0/s = 0.80
	TestTrue(TEXT("Drains smoothly after hold"), FMath::IsNearlyEqual(DAUIHudLogic::StepTrailingBar(State, 0.4f, 0.25f, 0.25f, 1.0f), 0.80f, 0.005f));
	// Settles at target without undershooting
	TestTrue(TEXT("Clamps cleanly to target"), FMath::IsNearlyEqual(DAUIHudLogic::StepTrailingBar(State, 0.4f, 2.0f, 0.25f, 1.0f), 0.40f, 0.001f));
	// Healing snaps trail up immediately
	TestTrue(TEXT("Snaps up on heal"), FMath::IsNearlyEqual(DAUIHudLogic::StepTrailingBar(State, 0.85f, 0.016f, 0.25f, 1.0f), 0.85f, 0.001f));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIHudPulseAndSweepTest, "DA.UI.Hud.LowHealthPulseAndCooldownSweep", DAUIHudTests::TestFlags)
bool FDAUIHudPulseAndSweepTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Healthy does not pulse"), DAUIHudLogic::ComputeLowHealthPulse(0.80f, 1.2f, 0.28f), 0.f);
	TestEqual(TEXT("Dead does not pulse"), DAUIHudLogic::ComputeLowHealthPulse(0.f, 1.2f, 0.28f), 0.f);
	const float CriticalPulse = DAUIHudLogic::ComputeLowHealthPulse(0.10f, 0.10f, 0.28f);
	TestTrue(TEXT("Critical health pulses within 0..1"), CriticalPulse > 0.f && CriticalPulse <= 1.f);

	float Peak = 0.f;
	TestTrue(TEXT("Cooldown starts at 1.0"), FMath::IsNearlyEqual(DAUIHudLogic::ComputeCooldownSweep(1.2f, Peak), 1.0f, 0.001f));
	TestTrue(TEXT("Halfway cooldown sweeps to 0.5"), FMath::IsNearlyEqual(DAUIHudLogic::ComputeCooldownSweep(0.6f, Peak), 0.5f, 0.001f));
	TestEqual(TEXT("Finished cooldown returns 0"), DAUIHudLogic::ComputeCooldownSweep(0.f, Peak), 0.f);
	TestEqual(TEXT("Finished cooldown resets peak"), Peak, 0.f);

	TestEqual(TEXT("Cleans BP enemy name"), DAUIHudLogic::CleanTargetDisplayName(TEXT("BP_BanditRaider_C_14")), FString(TEXT("Bandit Raider")));
	TestEqual(TEXT("Cleans C++ enemy name"), DAUIHudLogic::CleanTargetDisplayName(TEXT("DAEnemyCharacter_RootrotHulk_2")), FString(TEXT("Rootrot Hulk")));
	TestEqual(TEXT("Preserves readable display name"), DAUIHudLogic::CleanTargetDisplayName(TEXT("Mireborn Stag")), FString(TEXT("Mireborn Stag")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
