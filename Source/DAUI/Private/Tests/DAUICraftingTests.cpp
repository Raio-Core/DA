// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the crafting screen's list: filters, order and selection.
// Run: Window > Test Automation, filter "DA.UI.Crafting".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Loop/DAUICraftingLogic.h"

namespace DAUICraftingTests
{
	constexpr EAutomationTestFlags CraftingTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDAUICraftEntry MakeEntry(const TCHAR* Name, int32 RequiredLevel, int32 PlayerLevel, bool bMaterials, bool bByHand = false)
	{
		FDAUICraftEntry Entry;
		Entry.Row.RecipeId = FName(Name);
		Entry.Row.bCanCraft = bMaterials;
		Entry.Name = Name;
		Entry.RequiredLevel = RequiredLevel;
		Entry.PlayerLevel = PlayerLevel;
		Entry.bByHand = bByHand;
		return Entry;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUICraftingFilterTest, "DA.UI.Crafting.Filter", DAUICraftingTests::CraftingTestFlags)
bool FDAUICraftingFilterTest::RunTest(const FString& Parameters)
{
	using namespace DAUICraftingTests;
	const FDAUICraftEntry Easy = MakeEntry(TEXT("Easy"), 0, 1, true);
	const FDAUICraftEntry NoWood = MakeEntry(TEXT("NoWood"), 0, 1, false);
	const FDAUICraftEntry Soon = MakeEntry(TEXT("Soon"), 45, 30, true);
	const FDAUICraftEntry Far = MakeEntry(TEXT("Far"), 46, 30, true);

	TestTrue(TEXT("Skilled is within skill"), DAUICraftingLogic::Passes(NoWood, EDAUICraftFilter::WithinSkill, 15));
	TestTrue(TEXT("15 above is still shown"), DAUICraftingLogic::Passes(Soon, EDAUICraftFilter::WithinSkill, 15));
	TestFalse(TEXT("16 above is not"), DAUICraftingLogic::Passes(Far, EDAUICraftFilter::WithinSkill, 15));
	TestTrue(TEXT("Unless there is no limit"), DAUICraftingLogic::Passes(Far, EDAUICraftFilter::WithinSkill, -1));
	TestTrue(TEXT("Ready: skill and materials"), DAUICraftingLogic::Passes(Easy, EDAUICraftFilter::ReadyNow, 15));
	TestFalse(TEXT("Not ready: materials"), DAUICraftingLogic::Passes(NoWood, EDAUICraftFilter::ReadyNow, 15));
	TestFalse(TEXT("Not ready: skill"), DAUICraftingLogic::Passes(Soon, EDAUICraftFilter::ReadyNow, 15));
	TestTrue(TEXT("All means all"), DAUICraftingLogic::Passes(Far, EDAUICraftFilter::All, 0));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAUICraftingSortTest, "DA.UI.Crafting.SortAndSelection", DAUICraftingTests::CraftingTestFlags)
bool FDAUICraftingSortTest::RunTest(const FString& Parameters)
{
	using namespace DAUICraftingTests;
	TArray<FDAUICraftEntry> List = {
		MakeEntry(TEXT("Hand"), 0, 1, true, true),
		MakeEntry(TEXT("Zeal"), 10, 50, true),
		MakeEntry(TEXT("Bow"), 0, 1, false),
		MakeEntry(TEXT("Axe"), 20, 50, true),
	};
	auto Order = [&List]()
	{
		return FString::JoinBy(List, TEXT(","), [](const FDAUICraftEntry& Entry) { return Entry.Name; });
	};
	DAUICraftingLogic::Sort(List, EDAUICraftSort::ReadyFirst);
	TestEqual(TEXT("Ready first, then level, by hand last"), Order(), FString(TEXT("Zeal,Axe,Bow,Hand")));
	DAUICraftingLogic::Sort(List, EDAUICraftSort::SkillLevel);
	TestEqual(TEXT("By level"), Order(), FString(TEXT("Bow,Zeal,Axe,Hand")));
	DAUICraftingLogic::Sort(List, EDAUICraftSort::Name);
	TestEqual(TEXT("By name"), Order(), FString(TEXT("Axe,Bow,Zeal,Hand")));

	TestTrue(TEXT("Keeps the selection"), DAUICraftingLogic::PickSelection(List, TEXT("Bow")) == FName(TEXT("Bow")));
	TestTrue(TEXT("Falls back to the first"), DAUICraftingLogic::PickSelection(List, TEXT("Gone")) == FName(TEXT("Axe")));
	TestTrue(TEXT("Nothing to pick"), DAUICraftingLogic::PickSelection({}, TEXT("Bow")).IsNone());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
