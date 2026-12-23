// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// The d20 craft quality rules: difficulty, bonus, tiers, and that the odds on screen are the odds of the roll.
// Run: filter "DA.Gameplay.Crafting.Quality".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Crafting/DACraftQuality.h"
#include "Math/RandomStream.h"

namespace DACraftQualityTests
{
	constexpr EAutomationTestFlags QualityTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDACraftQualityCheck MakeCheck(int32 Modifier, int32 Difficulty)
	{
		FDACraftQualityCheck Check;
		Check.Modifier = Modifier;
		Check.Difficulty = Difficulty;
		return Check;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACraftQualityFormulaTest, "DA.Gameplay.Crafting.Quality.Formula", DACraftQualityTests::QualityTestFlags)
bool FDACraftQualityFormulaTest::RunTest(const FString& Parameters)
{
	FDACraftQualityRules Rules;
	Rules.BaseDifficulty = 8.f;
	Rules.DifficultyPerRequiredLevel = 0.1f;
	Rules.DifficultyPerCraftSecond = 0.05f;
	Rules.MaxDifficulty = 25;
	Rules.BonusPerSkillLevel = 0.1f;

	TestEqual(TEXT("8 + 5 + 2"), FDACraftQuality::DifficultyFor(Rules, 50, 40.f), 15);
	TestEqual(TEXT("A recipe's own difficulty wins"), FDACraftQuality::DifficultyFor(Rules, 50, 40.f, 12), 12);
	TestEqual(TEXT("Never above the limit"), FDACraftQuality::DifficultyFor(Rules, 1000, 40.f), 25);
	TestEqual(TEXT("A novice gets nothing"), FDACraftQuality::ModifierFor(Rules, 1.f), 0);
	TestEqual(TEXT("Level 70 is +7 even when it arrives a hair short"), FDACraftQuality::ModifierFor(Rules, 69.9999f), 7);
	TestEqual(TEXT("The station counts"), FDACraftQuality::ModifierFor(Rules, 70.f, -2), 5);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACraftQualityOddsTest, "DA.Gameplay.Crafting.Quality.Odds", DACraftQualityTests::QualityTestFlags)
bool FDACraftQualityOddsTest::RunTest(const FString& Parameters)
{
	using namespace DACraftQualityTests;
	FDACraftQualityRules Rules;
	Rules.FineMargin = 5;
	Rules.MasterworkMargin = 10;

	// +2 against 10: crude on 1-7, sound on 8-12, fine on 13-17, masterwork on 18-20.
	const FDACraftQualityOdds Odds = FDACraftQuality::OddsFor(Rules, MakeCheck(2, 10));
	TestEqual(TEXT("Crude"), Odds.Crude, 0.35f, 0.001f);
	TestEqual(TEXT("Standard"), Odds.Standard, 0.25f, 0.001f);
	TestEqual(TEXT("Fine"), Odds.Fine, 0.25f, 0.001f);
	TestEqual(TEXT("Masterwork"), Odds.Masterwork, 0.15f, 0.001f);

	TestEqual(TEXT("A natural 20 always shines"), FDACraftQuality::OddsFor(Rules, MakeCheck(0, 30)).Masterwork, 0.05f, 0.001f);
	TestEqual(TEXT("A natural 1 always fails"), FDACraftQuality::OddsFor(Rules, MakeCheck(40, 10)).Crude, 0.05f, 0.001f);
	Rules.bNaturalTwentyIsMasterwork = false;
	Rules.bNaturalOneIsCrude = false;
	TestEqual(TEXT("Unless switched off: 20"), FDACraftQuality::OddsFor(Rules, MakeCheck(0, 30)).Crude, 1.f, 0.001f);
	TestEqual(TEXT("Unless switched off: 1"), FDACraftQuality::OddsFor(Rules, MakeCheck(40, 10)).Masterwork, 1.f, 0.001f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACraftQualityRollTest, "DA.Gameplay.Crafting.Quality.RollMatchesOdds", DACraftQualityTests::QualityTestFlags)
bool FDACraftQualityRollTest::RunTest(const FString& Parameters)
{
	using namespace DACraftQualityTests;
	const FDACraftQualityRules Rules;
	const FDACraftQualityCheck Check = MakeCheck(3, 12);
	const FDACraftQualityOdds Odds = FDACraftQuality::OddsFor(Rules, Check);
	TestEqual(TEXT("The odds add up"), Odds.Crude + Odds.Success(), 1.f, 0.001f);

	FRandomStream Stream(1234);
	constexpr int32 Rolls = 20000;
	int32 Crude = 0;
	int32 Masterwork = 0;
	for (int32 Count = 0; Count < Rolls; ++Count)
	{
		const FDACraftQualityRoll Roll = FDACraftQuality::Roll(Rules, Check, &Stream);
		if (Roll.NaturalRoll < 1 || Roll.NaturalRoll > 20 || Roll.Tier != FDACraftQuality::TierFor(Rules, Roll.NaturalRoll, Check))
		{
			AddError(FString::Printf(TEXT("Rolled %d and got a tier the rules don't give"), Roll.NaturalRoll));
			return false;
		}
		Crude += Roll.Tier == EDACraftQualityTier::Crude ? 1 : 0;
		Masterwork += Roll.Tier == EDACraftQualityTier::Masterwork ? 1 : 0;
	}
	TestEqual(TEXT("Crude as often as promised"), static_cast<float>(Crude) / Rolls, Odds.Crude, 0.02f);
	TestEqual(TEXT("Masterwork as often as promised"), static_cast<float>(Masterwork) / Rolls, Odds.Masterwork, 0.02f);
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
