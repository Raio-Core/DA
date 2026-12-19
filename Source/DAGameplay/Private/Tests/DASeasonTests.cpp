// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Unit tests for the seasonal PvP rule: the season calendar, the loot and damage modifiers, and the built-in
// example rules. Plain data only: no world, actor or network is needed.
// Run: Window > Test Automation, filter "DA.Gameplay.Season", or
//   UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Season;Quit" -unattended -nullrhi -nosound
//
// Everything is qualified with DASeasonTests:: (no using-directive) so this file is safe in a unity build.

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Infamy/DAInfamyLedger.h"
#include "Infamy/DAInfamyTypes.h"
#include "Season/DASeasonPresets.h"
#include "Season/DASeasonRules.h"
#include "Zones/DAZoneRiskTypes.h"
#include <limits>

namespace DASeasonTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
	constexpr float Tolerance = 0.0001f;

	/** 2027-01-01 00:00:00 UTC. */
	constexpr int64 Jan1 = 1798761600;
	constexpr int64 Day = 86400;

	/** Three seasons with a one-week gap between the second and third. */
	TArray<FDASeasonWindow> Calendar()
	{
		TArray<FDASeasonWindow> Windows;
		Windows.Add(FDASeasonWindow(FName(TEXT("S1_Ashfall")), Jan1, Jan1 + 90 * Day));
		Windows.Add(FDASeasonWindow(FName(TEXT("S2_Thaw")), Jan1 + 90 * Day, Jan1 + 180 * Day));
		Windows.Add(FDASeasonWindow(FName(TEXT("S3_Embers")), Jan1 + 187 * Day, Jan1 + 270 * Day));
		return Windows;
	}

	FDADeathDropRules Borderland()
	{
		FDADeathDropRules Rules;
		Rules.InventoryDropShare = 0.5f;
		Rules.EquipmentDropShare = 0.25f;
		Rules.ExclusiveLootSeconds = 60.f;
		Rules.ContainerLifetimeSeconds = 600.f;
		return Rules;
	}

	FDAKillReport Kill(EDAZoneRiskTier Zone, float KillerPower, float VictimPower)
	{
		FDAKillReport Report;
		Report.Killer = FDAPlayerKey(FString(TEXT("Killer")));
		Report.Victim = FDAPlayerKey(FString(TEXT("Victim")));
		Report.ZoneTier = Zone;
		Report.bHasPowerGap = true;
		Report.KillerPower = KillerPower;
		Report.VictimPower = VictimPower;
		return Report;
	}

	bool HasErrorContaining(const TArray<FString>& Errors, const TCHAR* Text)
	{
		for (const FString& Error : Errors)
		{
			if (Error.Contains(Text))
			{
				return true;
			}
		}
		return false;
	}
}

// ---------------------------------------------------------------------------------------------------------------------
// Schedule
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonActiveTest, "DA.Gameplay.Season.Schedule.ActiveSeasonByClock", DASeasonTests::TestFlags)
bool FDASeasonActiveTest::RunTest(const FString& Parameters)
{
	using DASeasonTests::Jan1;
	using DASeasonTests::Day;
	const TArray<FDASeasonWindow> Windows = DASeasonTests::Calendar();

	TestEqual(TEXT("Before the first season: off-season"), FDASeasonSchedule::FindActive(Windows, Jan1 - 1), INDEX_NONE);
	TestEqual(TEXT("First second of S1 counts (start inclusive)"), FDASeasonSchedule::FindActive(Windows, Jan1), 0);
	TestEqual(TEXT("Middle of S1"), FDASeasonSchedule::FindActive(Windows, Jan1 + 45 * Day), 0);
	TestEqual(TEXT("Last second of S1"), FDASeasonSchedule::FindActive(Windows, Jan1 + 90 * Day - 1), 0);
	TestEqual(TEXT("S1's end is S2's start (end exclusive)"), FDASeasonSchedule::FindActive(Windows, Jan1 + 90 * Day), 1);
	TestEqual(TEXT("Gap between S2 and S3: off-season"), FDASeasonSchedule::FindActive(Windows, Jan1 + 183 * Day), INDEX_NONE);
	TestEqual(TEXT("S3"), FDASeasonSchedule::FindActive(Windows, Jan1 + 200 * Day), 2);
	TestEqual(TEXT("After the last season: off-season"), FDASeasonSchedule::FindActive(Windows, Jan1 + 270 * Day), INDEX_NONE);
	TestEqual(TEXT("Empty calendar"), FDASeasonSchedule::FindActive(TArray<FDASeasonWindow>(), Jan1), INDEX_NONE);

	TArray<FDASeasonWindow> WithBlank = Windows;
	WithBlank.Insert(FDASeasonWindow(NAME_None, Jan1 - Day, Jan1 + 400 * Day), 0);
	TestEqual(TEXT("An entry with no ID never applies"), FDASeasonSchedule::FindActive(WithBlank, Jan1 + 183 * Day), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonNextTest, "DA.Gameplay.Season.Schedule.NextSeason", DASeasonTests::TestFlags)
bool FDASeasonNextTest::RunTest(const FString& Parameters)
{
	using DASeasonTests::Jan1;
	using DASeasonTests::Day;
	TArray<FDASeasonWindow> Windows = DASeasonTests::Calendar();

	TestEqual(TEXT("Before S1: S1 is next"), FDASeasonSchedule::FindNext(Windows, Jan1 - 1), 0);
	TestEqual(TEXT("On S1's first second: S2 is next, not S1"), FDASeasonSchedule::FindNext(Windows, Jan1), 1);
	TestEqual(TEXT("In the gap: S3 is next"), FDASeasonSchedule::FindNext(Windows, Jan1 + 183 * Day), 2);
	TestEqual(TEXT("After everything: nothing scheduled"), FDASeasonSchedule::FindNext(Windows, Jan1 + 300 * Day), INDEX_NONE);

	// Order in the list doesn't matter, and a broken window (ends before it starts) is never "next".
	Windows.Insert(FDASeasonWindow(FName(TEXT("Broken")), Jan1 + 100 * Day, Jan1 + 99 * Day), 0);
	TestEqual(TEXT("Broken window skipped"), FDASeasonSchedule::FindNext(Windows, Jan1 + 95 * Day), 3);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonOverlapTest, "DA.Gameplay.Season.Schedule.OverlapLatestStartWins", DASeasonTests::TestFlags)
bool FDASeasonOverlapTest::RunTest(const FString& Parameters)
{
	using DASeasonTests::Jan1;
	using DASeasonTests::Day;
	TArray<FDASeasonWindow> Windows = DASeasonTests::Calendar();
	// A short event inside S1. Validation flags it, but the server must still pick one rule, the same way every time.
	Windows.Add(FDASeasonWindow(FName(TEXT("Event_Eclipse")), Jan1 + 10 * Day, Jan1 + 12 * Day));
	TestEqual(TEXT("Inside both: the one that started later"), FDASeasonSchedule::FindActive(Windows, Jan1 + 11 * Day), 3);
	TestEqual(TEXT("After the event: back to S1"), FDASeasonSchedule::FindActive(Windows, Jan1 + 12 * Day), 0);

	TArray<FDASeasonWindow> Twins;
	Twins.Add(FDASeasonWindow(FName(TEXT("A")), Jan1, Jan1 + Day));
	Twins.Add(FDASeasonWindow(FName(TEXT("B")), Jan1, Jan1 + 2 * Day));
	TestEqual(TEXT("Same start: the earlier entry"), FDASeasonSchedule::FindActive(Twins, Jan1), 0);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonForcedTest, "DA.Gameplay.Season.Schedule.ForcedSeasonWinsOverClock", DASeasonTests::TestFlags)
bool FDASeasonForcedTest::RunTest(const FString& Parameters)
{
	using DASeasonTests::Jan1;
	using DASeasonTests::Day;
	const TArray<FDASeasonWindow> Windows = DASeasonTests::Calendar();
	const int64 InS1 = Jan1 + 5 * Day;

	FDASeasonResolution Clock = FDASeasonSchedule::Resolve(Windows, InS1);
	TestEqual(TEXT("Clock: S1"), Clock.ActiveIndex, 0);
	TestFalse(TEXT("Clock: not forced"), Clock.bForced);
	TestEqual(TEXT("Clock: next is S2"), Clock.NextIndex, 1);

	FDASeasonResolution Forced = FDASeasonSchedule::Resolve(Windows, InS1, FName(TEXT("S3_Embers")));
	TestEqual(TEXT("Forced: S3"), Forced.ActiveIndex, 2);
	TestTrue(TEXT("Forced flag"), Forced.bForced);
	TestEqual(TEXT("Forced: next still comes from the clock"), Forced.NextIndex, 1);

	FDASeasonResolution Unknown = FDASeasonSchedule::Resolve(Windows, InS1, FName(TEXT("NoSuchSeason")));
	TestEqual(TEXT("Unknown forced ID is ignored"), Unknown.ActiveIndex, 0);
	TestFalse(TEXT("Unknown forced ID: not forced"), Unknown.bForced);

	FDASeasonResolution Gap = FDASeasonSchedule::Resolve(Windows, Jan1 + 183 * Day, FName(TEXT("S1_Ashfall")));
	TestEqual(TEXT("A past season can be forced in the gap"), Gap.ActiveIndex, 0);
	TestEqual(TEXT("FindById None"), FDASeasonSchedule::FindById(Windows, NAME_None), INDEX_NONE);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonValidateTest, "DA.Gameplay.Season.Schedule.ValidateReportsCalendarProblems", DASeasonTests::TestFlags)
bool FDASeasonValidateTest::RunTest(const FString& Parameters)
{
	using DASeasonTests::Jan1;
	using DASeasonTests::Day;
	TArray<FString> Errors;
	TestTrue(TEXT("Back-to-back seasons with a gap are fine"), FDASeasonSchedule::Validate(DASeasonTests::Calendar(), Errors));
	TestEqual(TEXT("No errors"), Errors.Num(), 0);

	TArray<FDASeasonWindow> Bad;
	Bad.Add(FDASeasonWindow(NAME_None, Jan1, Jan1 + Day));
	Bad.Add(FDASeasonWindow(FName(TEXT("Backwards")), Jan1 + 10 * Day, Jan1 + 10 * Day));
	Bad.Add(FDASeasonWindow(FName(TEXT("Twice")), Jan1 + 20 * Day, Jan1 + 30 * Day));
	Bad.Add(FDASeasonWindow(FName(TEXT("Twice")), Jan1 + 40 * Day, Jan1 + 50 * Day));
	Bad.Add(FDASeasonWindow(FName(TEXT("Overlaps")), Jan1 + 45 * Day, Jan1 + 60 * Day));
	Errors.Reset();
	TestFalse(TEXT("Problems found"), FDASeasonSchedule::Validate(Bad, Errors));
	TestTrue(TEXT("Missing ID"), DASeasonTests::HasErrorContaining(Errors, TEXT("no ID")));
	TestTrue(TEXT("Zero-length window"), DASeasonTests::HasErrorContaining(Errors, TEXT("Backwards ends at or before")));
	TestTrue(TEXT("Repeated ID"), DASeasonTests::HasErrorContaining(Errors, TEXT("Twice is used twice")));
	TestTrue(TEXT("Overlap"), DASeasonTests::HasErrorContaining(Errors, TEXT("Twice and Overlaps overlap")));
	TestEqual(TEXT("Exactly those four"), Errors.Num(), 4);
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Loot
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonLootTierTest, "DA.Gameplay.Season.Loot.TierStaysTheHardRule", DASeasonTests::TestFlags)
bool FDASeasonLootTierTest::RunTest(const FString& Parameters)
{
	FDASeasonLootModifiers Greedy;
	Greedy.PartialInventoryDropShareMultiplier = 4.f;
	Greedy.PartialEquipmentDropShareMultiplier = 4.f;
	Greedy.ExclusiveLootSecondsMultiplier = 2.f;
	Greedy.ContainerLifetimeMultiplier = 2.f;

	FDADeathDropRules Safe = DASeasonTests::Borderland();
	Greedy.Apply(EDAZoneRiskTier::Safe, Safe);
	TestEqual(TEXT("Heartland rules untouched"), Safe.InventoryDropShare, 0.5f);
	TestEqual(TEXT("Heartland still drops nothing"), Safe.GetInventoryDropBasisPoints(EDAZoneRiskTier::Safe), 0);
	TestEqual(TEXT("Heartland gear still drops nothing"), Safe.GetEquipmentDropBasisPoints(EDAZoneRiskTier::Safe), 0);
	TestEqual(TEXT("Heartland loot window untouched"), Safe.ExclusiveLootSeconds, 60.f);
	TestEqual(TEXT("Heartland remains lifetime untouched"), Safe.ContainerLifetimeSeconds, 600.f);

	FDADeathDropRules Full = DASeasonTests::Borderland();
	FDASeasonLootModifiers Gentle;
	Gentle.PartialInventoryDropShareMultiplier = 0.f;
	Gentle.PartialEquipmentDropShareMultiplier = 0.f;
	Gentle.Apply(EDAZoneRiskTier::Full, Full);
	TestEqual(TEXT("Wilds still drop the whole bag"), Full.GetInventoryDropBasisPoints(EDAZoneRiskTier::Full), FDADeathDropRules::FullShareBasisPoints);
	TestEqual(TEXT("Wilds still drop all unprotected gear"), Full.GetEquipmentDropBasisPoints(EDAZoneRiskTier::Full), FDADeathDropRules::FullShareBasisPoints);
	TestEqual(TEXT("Wilds shares are not touched"), Full.InventoryDropShare, 0.5f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonLootPartialTest, "DA.Gameplay.Season.Loot.BorderlandSharesScaleAndClamp", DASeasonTests::TestFlags)
bool FDASeasonLootPartialTest::RunTest(const FString& Parameters)
{
	FDASeasonLootModifiers Neutral;
	TestTrue(TEXT("Defaults are neutral"), Neutral.IsNeutral());
	FDADeathDropRules Same = DASeasonTests::Borderland();
	Neutral.Apply(EDAZoneRiskTier::Partial, Same);
	TestEqual(TEXT("Neutral: bag share"), Same.InventoryDropShare, 0.5f);
	TestEqual(TEXT("Neutral: lifetime"), Same.ContainerLifetimeSeconds, 600.f);

	FDASeasonLootModifiers More;
	More.PartialInventoryDropShareMultiplier = 1.5f;
	More.PartialEquipmentDropShareMultiplier = 6.f;
	More.ExclusiveLootSecondsMultiplier = 0.5f;
	More.ContainerLifetimeMultiplier = 1.5f;
	TestFalse(TEXT("Changed: not neutral"), More.IsNeutral());
	FDADeathDropRules Rules = DASeasonTests::Borderland();
	More.Apply(EDAZoneRiskTier::Partial, Rules);
	TestEqual(TEXT("Bag 0.5 x1.5"), Rules.InventoryDropShare, 0.75f, DASeasonTests::Tolerance);
	TestEqual(TEXT("Gear 0.25 x6 clamps to all"), Rules.EquipmentDropShare, 1.f, DASeasonTests::Tolerance);
	TestEqual(TEXT("Basis points follow"), Rules.GetInventoryDropBasisPoints(EDAZoneRiskTier::Partial), 7500);
	TestEqual(TEXT("Exclusive window halved"), Rules.ExclusiveLootSeconds, 30.f, DASeasonTests::Tolerance);
	TestEqual(TEXT("Remains last longer"), Rules.ContainerLifetimeSeconds, 900.f, DASeasonTests::Tolerance);

	FDASeasonLootModifiers BagOverflow;
	BagOverflow.PartialInventoryDropShareMultiplier = 4.f;
	FDADeathDropRules Overflow = DASeasonTests::Borderland();
	BagOverflow.Apply(EDAZoneRiskTier::Partial, Overflow);
	TestEqual(TEXT("Bag 0.5 x4 clamps to all"), Overflow.InventoryDropShare, 1.f, DASeasonTests::Tolerance);

	FDADeathDropRules WildsWindow = DASeasonTests::Borderland();
	More.Apply(EDAZoneRiskTier::Full, WildsWindow);
	TestEqual(TEXT("Wilds: loot window still scales"), WildsWindow.ExclusiveLootSeconds, 30.f, DASeasonTests::Tolerance);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonLootBadNumbersTest, "DA.Gameplay.Season.Loot.BadNumbersSwitchOffNotBlowUp", DASeasonTests::TestFlags)
bool FDASeasonLootBadNumbersTest::RunTest(const FString& Parameters)
{
	const float NaN = std::numeric_limits<float>::quiet_NaN();
	FDASeasonLootModifiers Bad;
	Bad.PartialInventoryDropShareMultiplier = NaN;
	Bad.PartialEquipmentDropShareMultiplier = -2.f;
	Bad.ExclusiveLootSecondsMultiplier = -1.f;
	Bad.ContainerLifetimeMultiplier = 0.f;

	FString Error;
	TestFalse(TEXT("Validate rejects them"), Bad.Validate(Error));
	TestFalse(TEXT("With a reason"), Error.IsEmpty());

	FDADeathDropRules Rules = DASeasonTests::Borderland();
	Bad.Apply(EDAZoneRiskTier::Partial, Rules);
	TestEqual(TEXT("NaN share multiplier: nothing drops"), Rules.InventoryDropShare, 0.f);
	TestEqual(TEXT("Negative share multiplier: nothing drops"), Rules.EquipmentDropShare, 0.f);
	TestEqual(TEXT("Negative window: open to all at once"), Rules.ExclusiveLootSeconds, 0.f);
	TestEqual(TEXT("Lifetime never below the floor"), Rules.ContainerLifetimeSeconds, FDASeasonLootModifiers::MinContainerLifetimeSeconds);

	FDASeasonLootModifiers Good;
	TestTrue(TEXT("Neutral validates"), Good.Validate(Error));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Damage
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonDamageTest, "DA.Gameplay.Season.Damage.PvPMultiplierByZone", DASeasonTests::TestFlags)
bool FDASeasonDamageTest::RunTest(const FString& Parameters)
{
	FDASeasonDamageModifiers Neutral;
	TestTrue(TEXT("Defaults are neutral"), Neutral.IsNeutral());
	TestEqual(TEXT("Neutral: x1"), Neutral.GetPvPMultiplier(EDAZoneRiskTier::Partial), 1.f);

	FDASeasonDamageModifiers Rule;
	Rule.SafePvPDamageMultiplier = 0.5f;
	Rule.PartialPvPDamageMultiplier = 0.75f;
	Rule.FullPvPDamageMultiplier = 1.25f;
	TestEqual(TEXT("Heartland"), Rule.GetPvPMultiplier(EDAZoneRiskTier::Safe), 0.5f);
	TestEqual(TEXT("Borderland"), Rule.GetPvPMultiplier(EDAZoneRiskTier::Partial), 0.75f);
	TestEqual(TEXT("Wilds"), Rule.GetPvPMultiplier(EDAZoneRiskTier::Full), 1.25f);
	FString Error;
	TestTrue(TEXT("Validates"), Rule.Validate(Error));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonDamageClampTest, "DA.Gameplay.Season.Damage.BadNumbersAreClamped", DASeasonTests::TestFlags)
bool FDASeasonDamageClampTest::RunTest(const FString& Parameters)
{
	FDASeasonDamageModifiers Bad;
	Bad.SafePvPDamageMultiplier = std::numeric_limits<float>::quiet_NaN();
	Bad.PartialPvPDamageMultiplier = -1.f;
	Bad.FullPvPDamageMultiplier = 20.f;
	TestEqual(TEXT("NaN: no change"), Bad.GetPvPMultiplier(EDAZoneRiskTier::Safe), 1.f);
	TestEqual(TEXT("Negative: no damage, never healing"), Bad.GetPvPMultiplier(EDAZoneRiskTier::Partial), 0.f);
	TestEqual(TEXT("Typo 20: capped"), Bad.GetPvPMultiplier(EDAZoneRiskTier::Full), FDASeasonDamageModifiers::MaxPvPDamageMultiplier);
	FString Error;
	TestFalse(TEXT("Validate rejects them"), Bad.Validate(Error));

	FDASeasonDamageModifiers OnlyHigh;
	OnlyHigh.FullPvPDamageMultiplier = 5.5f;
	TestFalse(TEXT("Above the cap fails validation"), OnlyHigh.Validate(Error));
	OnlyHigh.FullPvPDamageMultiplier = 5.f;
	TestTrue(TEXT("At the cap passes"), OnlyHigh.Validate(Error));
	return true;
}

// ---------------------------------------------------------------------------------------------------------------------
// Presets and the whole rule
// ---------------------------------------------------------------------------------------------------------------------

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonPresetsValidTest, "DA.Gameplay.Season.Presets.AllValidAndDistinct", DASeasonTests::TestFlags)
bool FDASeasonPresetsValidTest::RunTest(const FString& Parameters)
{
	TArray<FName> Ids;
	for (const EDASeasonRulePreset Preset : FDASeasonPresets::All())
	{
		const FDASeasonRuleSet Rule = FDASeasonPresets::Make(Preset);
		const FString Name = FDASeasonPresets::GetName(Preset);
		FString Error;
		TestTrue(FString::Printf(TEXT("%s validates"), *Name), Rule.Validate(Error));
		TestEqual(FString::Printf(TEXT("%s ID"), *Name), Rule.Infamy.SeasonId, FName(*(FString(TEXT("Preset_")) + Name)));
		TestFalse(FString::Printf(TEXT("%s ID unique"), *Name), Ids.Contains(Rule.Infamy.SeasonId));
		Ids.Add(Rule.Infamy.SeasonId);

		const FDAPvPSeasonModifiers NeutralInfamy;
		const bool bChangesInfamy = Rule.Infamy.InfamyGainMultiplier != NeutralInfamy.InfamyGainMultiplier
			|| Rule.Infamy.PartialZoneGapMultiplier != NeutralInfamy.PartialZoneGapMultiplier
			|| Rule.Infamy.FullZoneFlatBonus != NeutralInfamy.FullZoneFlatBonus
			|| Rule.Infamy.DecayMultiplier != NeutralInfamy.DecayMultiplier
			|| Rule.Infamy.BountyRewardMultiplier != NeutralInfamy.BountyRewardMultiplier;
		const bool bChangesSomething = bChangesInfamy || !Rule.Loot.IsNeutral() || !Rule.Damage.IsNeutral();
		TestTrue(FString::Printf(TEXT("%s changes something (only Neutral doesn't)"), *Name), bChangesSomething == (Preset != EDASeasonRulePreset::Neutral));
	}
	TestEqual(TEXT("Seven presets"), Ids.Num(), 7);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonPresetsNameTest, "DA.Gameplay.Season.Presets.FindByName", DASeasonTests::TestFlags)
bool FDASeasonPresetsNameTest::RunTest(const FString& Parameters)
{
	EDASeasonRulePreset Found = EDASeasonRulePreset::Neutral;
	TestTrue(TEXT("Exact"), FDASeasonPresets::FindByName(TEXT("Plunder"), Found));
	TestEqual(TEXT("Exact: Plunder"), static_cast<int32>(Found), static_cast<int32>(EDASeasonRulePreset::Plunder));
	TestTrue(TEXT("Any case"), FDASeasonPresets::FindByName(TEXT("bloodmoon"), Found));
	TestEqual(TEXT("Any case: Blood Moon"), static_cast<int32>(Found), static_cast<int32>(EDASeasonRulePreset::BloodMoon));
	TestTrue(TEXT("With prefix (the rule ID)"), FDASeasonPresets::FindByName(TEXT("Preset_IronSkin"), Found));
	TestEqual(TEXT("With prefix: Iron Skin"), static_cast<int32>(Found), static_cast<int32>(EDASeasonRulePreset::IronSkin));
	Found = EDASeasonRulePreset::Truce;
	TestFalse(TEXT("Unknown"), FDASeasonPresets::FindByName(TEXT("Mayhem"), Found));
	TestEqual(TEXT("Unknown leaves the output alone"), static_cast<int32>(Found), static_cast<int32>(EDASeasonRulePreset::Truce));
	TestFalse(TEXT("Empty"), FDASeasonPresets::FindByName(FString(), Found));
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonPresetEffectsTest, "DA.Gameplay.Season.Presets.ExampleRulesReachTheirSystems", DASeasonTests::TestFlags)
bool FDASeasonPresetEffectsTest::RunTest(const FString& Parameters)
{
	// Default infamy rules: borderland 1x, wilds 0x and no flat infamy. A kill at double the victim's power.
	const FDAInfamyRules InfamyRules;
	const FDAKillReport BorderKill = DASeasonTests::Kill(EDAZoneRiskTier::Partial, 20.f, 10.f);
	const FDAKillReport WildsKill = DASeasonTests::Kill(EDAZoneRiskTier::Full, 20.f, 10.f);
	const float BaseBorder = FDAInfamyLedger::ComputeKillInfamy(InfamyRules, FDAPvPSeasonModifiers(), BorderKill, EDAInfamyTier::Clean, false);
	TestTrue(TEXT("Baseline: preying in the borderland is infamous"), BaseBorder > 0.f);
	TestEqual(TEXT("Baseline: the wilds give none"),
		FDAInfamyLedger::ComputeKillInfamy(InfamyRules, FDAPvPSeasonModifiers(), WildsKill, EDAInfamyTier::Clean, false), 0.f);

	const FDASeasonRuleSet BloodMoon = FDASeasonPresets::Make(EDASeasonRulePreset::BloodMoon);
	TestEqual(TEXT("Blood Moon doubles borderland infamy"),
		FDAInfamyLedger::ComputeKillInfamy(InfamyRules, BloodMoon.Infamy, BorderKill, EDAInfamyTier::Clean, false), BaseBorder * 2.f, 0.01f);

	const FDASeasonRuleSet Wardens = FDASeasonPresets::Make(EDASeasonRulePreset::WardensWatch);
	TestEqual(TEXT("Wardens' Watch: 15 infamy per kill in the wilds"),
		FDAInfamyLedger::ComputeKillInfamy(InfamyRules, Wardens.Infamy, WildsKill, EDAInfamyTier::Clean, false), 15.f, 0.01f);

	const FDASeasonRuleSet Plunder = FDASeasonPresets::Make(EDASeasonRulePreset::Plunder);
	FDADeathDropRules Border = FDADeathDropRules::MakeDefault(EDAZoneRiskTier::Partial);
	Plunder.Loot.Apply(EDAZoneRiskTier::Partial, Border);
	TestEqual(TEXT("Plunder: default borderland bag 50% becomes 75%"), Border.GetInventoryDropBasisPoints(EDAZoneRiskTier::Partial), 7500);
	TestEqual(TEXT("Plunder: default borderland gear 25% becomes 50%"), Border.GetEquipmentDropBasisPoints(EDAZoneRiskTier::Partial), 5000);
	FDADeathDropRules Heart = FDADeathDropRules::MakeDefault(EDAZoneRiskTier::Safe);
	Plunder.Loot.Apply(EDAZoneRiskTier::Safe, Heart);
	TestEqual(TEXT("Plunder: heartland still drops nothing"), Heart.GetInventoryDropBasisPoints(EDAZoneRiskTier::Safe), 0);

	const FDASeasonRuleSet Truce = FDASeasonPresets::Make(EDASeasonRulePreset::Truce);
	TestEqual(TEXT("Truce: half damage in the heartland"), Truce.Damage.GetPvPMultiplier(EDAZoneRiskTier::Safe), 0.5f);
	TestEqual(TEXT("Truce: the wilds are untouched"), Truce.Damage.GetPvPMultiplier(EDAZoneRiskTier::Full), 1.f);

	const FDASeasonRuleSet Hunting = FDASeasonPresets::Make(EDASeasonRulePreset::HuntingSeason);
	TestEqual(TEXT("Hunting Season: automatic bounties pay double"),
		FDAInfamyLedger::ComputeSystemBountyReward(InfamyRules, Hunting.Infamy, EDAInfamyTier::Wanted, 99),
		FDAInfamyLedger::ComputeSystemBountyReward(InfamyRules, FDAPvPSeasonModifiers(), EDAInfamyTier::Wanted, 99) * 2);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASeasonRuleSetValidateTest, "DA.Gameplay.Season.Rule.ValidateCoversAllThreeParts", DASeasonTests::TestFlags)
bool FDASeasonRuleSetValidateTest::RunTest(const FString& Parameters)
{
	FString Error;
	FDASeasonRuleSet Rule;
	TestTrue(TEXT("Neutral rule validates"), Rule.Validate(Error));

	Rule.Infamy.BountyRewardMultiplier = -1.f;
	TestFalse(TEXT("Bad infamy number"), Rule.Validate(Error));
	Rule.Infamy.BountyRewardMultiplier = 1.f;

	Rule.Loot.ContainerLifetimeMultiplier = -1.f;
	TestFalse(TEXT("Bad loot number"), Rule.Validate(Error));
	Rule.Loot.ContainerLifetimeMultiplier = 1.f;

	Rule.Damage.PartialPvPDamageMultiplier = 9.f;
	TestFalse(TEXT("Bad damage number"), Rule.Validate(Error));

	TestTrue(TEXT("Null asset gives the neutral rule"), FDASeasonRuleSet::FromAsset(nullptr).Damage.IsNeutral());
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
