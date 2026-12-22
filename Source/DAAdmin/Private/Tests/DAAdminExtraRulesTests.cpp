// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Pure helpers behind the rule-setting admin commands. Run: filter "DA.Admin.ExtraRules".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAAdminExtraRules.h"

namespace DAAdminExtraRulesTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminExtraRulesTierTest, "DA.Admin.ExtraRules.TierWords", DAAdminExtraRulesTests::Flags)
bool FDAAdminExtraRulesTierTest::RunTest(const FString& Parameters)
{
	TestTrue(TEXT("off"), DAAdminExtraRules::ParseTierChoice(TEXT("off")) == EDAAdminTierChoice::Off);
	TestTrue(TEXT("Safe, any case"), DAAdminExtraRules::ParseTierChoice(TEXT("SAFE")) == EDAAdminTierChoice::Safe);
	TestTrue(TEXT("partial"), DAAdminExtraRules::ParseTierChoice(TEXT("partial")) == EDAAdminTierChoice::Partial);
	TestTrue(TEXT("full, spaces trimmed"), DAAdminExtraRules::ParseTierChoice(TEXT(" full ")) == EDAAdminTierChoice::Full);
	TestTrue(TEXT("junk"), DAAdminExtraRules::ParseTierChoice(TEXT("wilds")) == EDAAdminTierChoice::Invalid);
	TestTrue(TEXT("empty"), DAAdminExtraRules::ParseTierChoice(FString()) == EDAAdminTierChoice::Invalid);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminExtraRulesSiegeTest, "DA.Admin.ExtraRules.SiegeTargets", DAAdminExtraRulesTests::Flags)
bool FDAAdminExtraRulesSiegeTest::RunTest(const FString& Parameters)
{
	int64 SiegeId = 0;
	FName TerritoryId;
	TestTrue(TEXT("A number is a siege ID"), DAAdminExtraRules::ParseSiegeTarget(TEXT("12"), SiegeId, TerritoryId));
	TestEqual(TEXT("Siege 12"), SiegeId, static_cast<int64>(12));
	TestTrue(TEXT("No territory with a number"), TerritoryId.IsNone());

	TestTrue(TEXT("A word is a territory"), DAAdminExtraRules::ParseSiegeTarget(TEXT("Stonebridge"), SiegeId, TerritoryId));
	TestEqual(TEXT("No siege ID with a word"), SiegeId, static_cast<int64>(0));
	TestTrue(TEXT("Territory Stonebridge"), TerritoryId == FName(TEXT("Stonebridge")));

	TestFalse(TEXT("Empty"), DAAdminExtraRules::ParseSiegeTarget(TEXT(""), SiegeId, TerritoryId));
	TestFalse(TEXT("Zero is no siege"), DAAdminExtraRules::ParseSiegeTarget(TEXT("0"), SiegeId, TerritoryId));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAdminExtraRulesSecondsTest, "DA.Admin.ExtraRules.FormatSeconds", DAAdminExtraRulesTests::Flags)
bool FDAAdminExtraRulesSecondsTest::RunTest(const FString& Parameters)
{
	TestEqual(TEXT("Zero"), DAAdminExtraRules::FormatSeconds(0), FString(TEXT("0s")));
	TestEqual(TEXT("Negative reads as zero"), DAAdminExtraRules::FormatSeconds(-5), FString(TEXT("0s")));
	TestEqual(TEXT("Mixed"), DAAdminExtraRules::FormatSeconds(86400 + 2 * 3600 + 5 * 60 + 10), FString(TEXT("1d 2h 5m 10s")));
	TestEqual(TEXT("Whole hours"), DAAdminExtraRules::FormatSeconds(3 * 3600), FString(TEXT("3h")));
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
