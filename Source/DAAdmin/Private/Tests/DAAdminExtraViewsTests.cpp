// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Pure helpers behind the extra admin views (items, take). Run: filter "DA.Admin.ExtraViews".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAdminExtraViews.h"

namespace DAAdminExtraViewsTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminExtraViewsFilterTest, "DA.Admin.ExtraViews.FilterAndRows", DAAdminExtraViewsTests::Flags)
bool FDAAdminExtraViewsFilterTest::RunTest(const FString& Parameters)
{
	const TArray<FName> Ids = {FName(TEXT("Item_IronOre")), FName(TEXT("Item_IronIngot")), FName(TEXT("Item_Plank")), FName(TEXT("Item_Grain"))};
	TestEqual(TEXT("Empty filter keeps all"), DAAdminExtraViews::FilterIds(Ids, FString()).Num(), 4);
	const TArray<FString> Iron = DAAdminExtraViews::FilterIds(Ids, TEXT("iron"));
	TestEqual(TEXT("Any case"), Iron.Num(), 2);
	TestEqual(TEXT("Order kept"), Iron.Num() == 2 ? Iron[0] : FString(), FString(TEXT("Item_IronOre")));
	TestEqual(TEXT("No match"), DAAdminExtraViews::FilterIds(Ids, TEXT("sword")).Num(), 0);

	const TArray<FString> Names = {TEXT("a"), TEXT("b"), TEXT("c"), TEXT("d"), TEXT("e")};
	const TArray<FString> Rows = DAAdminExtraViews::PackRows(Names, 2, 100);
	TestEqual(TEXT("Three rows of two"), Rows.Num(), 3);
	TestEqual(TEXT("First row"), Rows.Num() > 0 ? Rows[0] : FString(), FString(TEXT("a, b")));
	TestEqual(TEXT("Last row is the odd one"), Rows.Num() > 2 ? Rows[2] : FString(), FString(TEXT("e")));
	TestEqual(TEXT("Name cap"), DAAdminExtraViews::PackRows(Names, 2, 3).Num(), 2);
	TestEqual(TEXT("Zero width treated as one"), DAAdminExtraViews::PackRows(Names, 0, 100).Num(), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminExtraViewsCapTest, "DA.Admin.ExtraViews.ReplyCapAndCounts", DAAdminExtraViewsTests::Flags)
bool FDAAdminExtraViewsCapTest::RunTest(const FString& Parameters)
{
	TArray<FString> Lines;
	for (int32 LineIndex = 0; LineIndex < 5; ++LineIndex)
	{
		Lines.Add(FString::Printf(TEXT("line %d"), LineIndex));
	}
	TestEqual(TEXT("Under the cap: all lines"), DAAdminExtraViews::JoinCapped(Lines, 10), FString(TEXT("line 0\nline 1\nline 2\nline 3\nline 4")));
	TestEqual(TEXT("Over the cap: cut with a note"), DAAdminExtraViews::JoinCapped(Lines, 2), FString(TEXT("line 0\nline 1\n(more lines cut)")));

	int64 Count = 0;
	TestTrue(TEXT("Plain count"), DAAdminExtraViews::ParseCount(TEXT("5"), 100, Count) && Count == 5);
	TestTrue(TEXT("At the cap"), DAAdminExtraViews::ParseCount(TEXT("100"), 100, Count) && Count == 100);
	TestFalse(TEXT("Over the cap"), DAAdminExtraViews::ParseCount(TEXT("101"), 100, Count));
	TestFalse(TEXT("Zero"), DAAdminExtraViews::ParseCount(TEXT("0"), 100, Count));
	TestFalse(TEXT("Negative"), DAAdminExtraViews::ParseCount(TEXT("-3"), 100, Count));
	TestFalse(TEXT("Junk"), DAAdminExtraViews::ParseCount(TEXT("3x"), 100, Count));
	TestFalse(TEXT("Huge"), DAAdminExtraViews::ParseCount(TEXT("99999999999999999999"), 100, Count));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
