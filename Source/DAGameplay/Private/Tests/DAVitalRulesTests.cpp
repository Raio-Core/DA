// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the plain vital rules (max floors, current pulled down when its max drops). No world needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Vitals".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAVitalRules.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAVitalRulesTest, "DA.Gameplay.Vitals.Rules.CurrentFollowsLowerMaxOnly", EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)
bool FDAVitalRulesTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Max drops below current: current follows"), DAVitalRules::CurrentAfterMaxChange(150.f, 100.f), 100.f);
	TestEqual(TEXT("Max drops but stays above current: unchanged"), DAVitalRules::CurrentAfterMaxChange(80.f, 100.f), 80.f);
	TestEqual(TEXT("Max rises: current is not refilled"), DAVitalRules::CurrentAfterMaxChange(80.f, 200.f), 80.f);
	TestEqual(TEXT("Max at zero (shield, mana): current to zero"), DAVitalRules::CurrentAfterMaxChange(30.f, 0.f), 0.f);
	TestEqual(TEXT("Negative max never pushes current below zero"), DAVitalRules::CurrentAfterMaxChange(30.f, -5.f), 0.f);
	TestEqual(TEXT("Already empty stays empty"), DAVitalRules::CurrentAfterMaxChange(0.f, 50.f), 0.f);

	TestEqual(TEXT("MaxHealth never below its floor"), DAVitalRules::ClampMax(-40.f, DAVitalRules::MinMaxHealth), DAVitalRules::MinMaxHealth);
	TestEqual(TEXT("MaxStamina never below its floor"), DAVitalRules::ClampMax(0.f, DAVitalRules::MinMaxStamina), DAVitalRules::MinMaxStamina);
	TestEqual(TEXT("Max above floor unchanged"), DAVitalRules::ClampMax(120.f, DAVitalRules::MinMaxHealth), 120.f);
	TestTrue(TEXT("Gear can never take MaxHealth to zero"), DAVitalRules::MinMaxHealth > 0.f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
