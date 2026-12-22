// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "Dice/DADiceSubsystem.h"
#include "Skills/DASkillPresets.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDADiceRollTest, "DA.Gameplay.Dice.D20AndExpressions",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDADiceRollTest::RunTest(const FString& Parameters)
{
	FRandomStream Stream(42);
	const FDADiceRollResult Normal = UDADiceSubsystem::RollD20(3, 12, EDADiceRollMode::Normal, TEXT("Acrobatics"), &Stream);
	TestTrue(TEXT("Normal d20 in range 1..20"), Normal.RawD20 >= 1 && Normal.RawD20 <= 20);
	TestEqual(TEXT("Total equals RawD20 + Modifier"), Normal.Total, Normal.RawD20 + 3);
	TestEqual(TEXT("SecondD20 is 0 in Normal mode"), Normal.SecondD20, 0);

	FRandomStream AdvStream(99);
	const FDADiceRollResult Adv = UDADiceSubsystem::RollD20(2, 10, EDADiceRollMode::Advantage, TEXT("Attack"), &AdvStream);
	TestTrue(TEXT("Advantage picks higher of two rolls"), Adv.RawD20 >= Adv.SecondD20 && Adv.SecondD20 >= 1);

	FRandomStream DisStream(99);
	const FDADiceRollResult Dis = UDADiceSubsystem::RollD20(2, 10, EDADiceRollMode::Disadvantage, TEXT("Stealth"), &DisStream);
	TestTrue(TEXT("Disadvantage picks lower of two rolls"), Dis.RawD20 <= Dis.SecondD20 && Dis.RawD20 >= 1);

	FString Formatted;
	int32 Total = 0;
	TestTrue(TEXT("Valid expression 2d6+3 parses"), UDADiceSubsystem::TryParseAndRoll(TEXT("2d6+3"), Formatted, Total, &Stream));
	TestTrue(TEXT("2d6+3 total in 5..15"), Total >= 5 && Total <= 15);
	TestFalse(TEXT("Invalid expression fails"), UDADiceSubsystem::TryParseAndRoll(TEXT("abc"), Formatted, Total, &Stream));

	// Verify Acrobatics skill preset exists.
	const TArray<FDASkillSpec> Skills = DASkillPresets::MakeAll();
	const bool bHasAcrobatics = Skills.ContainsByPredicate([](const FDASkillSpec& Spec)
	{
		return Spec.SkillId == FName(TEXT("Skill_Acrobatics"));
	});
	TestTrue(TEXT("Acrobatics skill preset registered"), bHasAcrobatics);
	return true;
}

#endif
