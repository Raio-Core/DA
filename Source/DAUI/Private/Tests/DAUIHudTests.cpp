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

#endif // WITH_DEV_AUTOMATION_TESTS
