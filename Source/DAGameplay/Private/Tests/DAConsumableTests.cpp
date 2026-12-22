// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAConsumableTypes.h"
#include "Items/DAItemDefinition.h"
#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

namespace DAConsumableTests
{
	static constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAConsumableRulesTest, "DA.Gameplay.Items.Consumables.RulesAndCooldowns", DAConsumableTests::TestFlags)
bool FDAConsumableRulesTest::RunTest(const FString& Parameters)
{
	UDAItemDefinition* Bread = NewObject<UDAItemDefinition>();
	Bread->bIsConsumable = true;
	Bread->Consumable = FDAConsumableStats::MakePreset(EDAConsumableKind::Food);

	UDAItemDefinition* Potion = NewObject<UDAItemDefinition>();
	Potion->bIsConsumable = true;
	Potion->Consumable = FDAConsumableStats::MakePreset(EDAConsumableKind::Potion);

	UDAItemDefinition* Bandage = NewObject<UDAItemDefinition>();
	Bandage->bIsConsumable = true;
	Bandage->Consumable = FDAConsumableStats::MakePreset(EDAConsumableKind::Bandage);

	UDAItemDefinition* Rock = NewObject<UDAItemDefinition>();
	Rock->bIsConsumable = false;

	TestEqual(TEXT("Non-consumable rejected"), FDAConsumableRules::CanConsume(Rock, false, 10.0, 0.0), EDAConsumeResult::NotConsumable);
	TestEqual(TEXT("Food allowed out of combat"), FDAConsumableRules::CanConsume(Bread, false, 10.0, 0.0), EDAConsumeResult::Success);
	TestEqual(TEXT("Potion allowed in combat"), FDAConsumableRules::CanConsume(Potion, true, 10.0, 0.0), EDAConsumeResult::Success);
	TestEqual(TEXT("Bandage blocked in combat"), FDAConsumableRules::CanConsume(Bandage, true, 10.0, 0.0), EDAConsumeResult::BlockedInCombat);
	TestEqual(TEXT("Bandage allowed out of combat"), FDAConsumableRules::CanConsume(Bandage, false, 10.0, 0.0), EDAConsumeResult::Success);

	const double CooldownEnd = FDAConsumableRules::ComputeNextCooldownEnd(10.0, Potion->Consumable.CooldownSeconds);
	TestEqual(TEXT("Potion on cooldown at 15s"), FDAConsumableRules::CanConsume(Potion, false, 15.0, CooldownEnd), EDAConsumeResult::OnCooldown);
	TestEqual(TEXT("Potion ready after 25s"), FDAConsumableRules::CanConsume(Potion, false, 25.0, CooldownEnd), EDAConsumeResult::Success);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
