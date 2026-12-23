// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DADurability.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace DADurabilityTests
{
	static constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADurabilityWearTest, "DA.Gameplay.Items.Durability.WearAndEffectiveness", DADurabilityTests::TestFlags)
bool FDADurabilityWearTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Pristine at 100/100"), FDADurabilityRules::GetCondition(100, 100), EDADurabilityCondition::Pristine);
	TestEqual(TEXT("Pristine effectiveness 1.0"), FDADurabilityRules::GetEffectivenessMultiplier(100, 100), 1.00f);

	int32 Dur = FDADurabilityRules::ApplyWear(100, 100, 40);
	TestEqual(TEXT("Durability after 40 wear"), Dur, 60);
	TestEqual(TEXT("Worn at 60/100"), FDADurabilityRules::GetCondition(Dur, 100), EDADurabilityCondition::Worn);
	TestEqual(TEXT("Worn effectiveness 0.90"), FDADurabilityRules::GetEffectivenessMultiplier(Dur, 100), 0.90f);

	Dur = FDADurabilityRules::ApplyWear(Dur, 100, 40);
	TestEqual(TEXT("Durability after +40 wear"), Dur, 20);
	TestEqual(TEXT("Damaged at 20/100"), FDADurabilityRules::GetCondition(Dur, 100), EDADurabilityCondition::Damaged);
	TestEqual(TEXT("Damaged effectiveness 0.70"), FDADurabilityRules::GetEffectivenessMultiplier(Dur, 100), 0.70f);

	Dur = FDADurabilityRules::ApplyWear(Dur, 100, 50);
	TestEqual(TEXT("Durability clamps at 0"), Dur, 0);
	TestEqual(TEXT("Broken at 0/100"), FDADurabilityRules::GetCondition(Dur, 100), EDADurabilityCondition::Broken);
	TestEqual(TEXT("Broken effectiveness 0.25"), FDADurabilityRules::GetEffectivenessMultiplier(Dur, 100), 0.25f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADurabilityRepairTest, "DA.Gameplay.Items.Durability.RepairAndRemaining", DADurabilityTests::TestFlags)
bool FDADurabilityRepairTest::RunTest(const FString& Parameters)
{
	const int32 Repaired = FDADurabilityRules::ApplyRepair(70, 100, 50);
	TestEqual(TEXT("Repair clamps at MaxDurability"), Repaired, 100);

	TestEqual(TEXT("An item with no wear is whole"), FDADurabilityRules::Remaining(0, 100), 100);
	TestEqual(TEXT("Wear comes off the maximum"), FDADurabilityRules::Remaining(30, 100), 70);
	TestEqual(TEXT("Wear past a lowered maximum is broken, not negative"), FDADurabilityRules::Remaining(150, 100), 0);
	TestEqual(TEXT("Indestructible items have no durability to show"), FDADurabilityRules::Remaining(5, 0), 0);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
