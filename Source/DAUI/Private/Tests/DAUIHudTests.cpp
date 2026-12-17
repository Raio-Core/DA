// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the combat HUD's pure helpers. No world or widget is needed.
// Run: Window > Test Automation, filter "DA.UI.Hud", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.UI.Hud;Quit" -unattended -nullrhi -nosound

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAUIHudLogic.h"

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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUIHudDodgeTest, "DA.UI.Hud.DodgeState", DAUIHudTests::TestFlags)
bool FDAUIHudDodgeTest::RunTest(const FString& Parameters)
{
	using EDodgeState = DAUIHudLogic::EDodgeState;
	TestTrue(TEXT("idle"), DAUIHudLogic::ResolveDodgeState(false, false) == EDodgeState::Ready);
	TestTrue(TEXT("start-up or recovery"), DAUIHudLogic::ResolveDodgeState(false, true) == EDodgeState::Dodging);
	TestTrue(TEXT("i-frames"), DAUIHudLogic::ResolveDodgeState(true, true) == EDodgeState::Invulnerable);
	TestTrue(TEXT("i-frames win even if the dodging tag lags"), DAUIHudLogic::ResolveDodgeState(true, false) == EDodgeState::Invulnerable);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
