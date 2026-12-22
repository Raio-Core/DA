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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACurved264DiceTest, "DA.Gameplay.Dice.Curved264BellCurve",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDACurved264DiceTest::RunTest(const FString& Parameters)
{
	FRandomStream Stream(777);
	double Sum = 0.0;
	for (int32 i = 0; i < 300; ++i)
	{
		const FDAFineRollResult R = UDADiceSubsystem::RollCurved264(10, 140, EDADiceRollMode::Normal, TEXT("Smithing"), &Stream);
		TestTrue(TEXT("3d88 Raw264 in 3..264"), R.Raw264 >= 3 && R.Raw264 <= 264);
		TestEqual(TEXT("Total equals Raw264 + Modifier"), R.Total, R.Raw264 + 10);
		TestEqual(TEXT("Margin equals Total - DC"), R.Margin, R.Total - 140);
		Sum += R.Raw264;
	}
	const double Mean = Sum / 300.0;
	TestTrue(TEXT("3d88 mean clusters around 133.5 (120..147)"), Mean >= 120.0 && Mean <= 147.0);

	FRandomStream AdvStream(42);
	const FDAFineRollResult Adv = UDADiceSubsystem::RollCurved264(0, 130, EDADiceRollMode::Advantage, TEXT("Craft"), &AdvStream);
	TestTrue(TEXT("Advantage picks higher 3d88 roll"), Adv.Raw264 >= Adv.Second264 && Adv.Second264 >= 3);
	TestEqual(TEXT("D20 DC 15 maps to 195 on 264 scale"), UDADiceSubsystem::ConvertD20ToDC264(15), 195);
	TestEqual(TEXT("D20 DC 15 maps to 750 on 1000 scale"), UDADiceSubsystem::ConvertD20ToDC1000(15), 750);

	double Sum1000 = 0.0;
	for (int32 i = 0; i < 200; ++i)
	{
		const FDAFineRollResult R1000 = UDADiceSubsystem::RollCurved1000(25, 500, EDADiceRollMode::Normal, TEXT("Craft1000"), &Stream);
		TestTrue(TEXT("4d250 in 4..1000"), R1000.Raw264 >= 4 && R1000.Raw264 <= 1000);
		Sum1000 += R1000.Raw264;
	}
	const double Mean1000 = Sum1000 / 200.0;
	TestTrue(TEXT("4d250 mean clusters near 502 (450..555)"), Mean1000 >= 450.0 && Mean1000 <= 555.0);

	const FDAFineRollResult R10k = UDADiceSubsystem::RollPrecision10000(100, 5000, EDADiceRollMode::Normal, TEXT("RareLoot"), &Stream);
	TestTrue(TEXT("5d2000 in 5..10000"), R10k.Raw264 >= 5 && R10k.Raw264 <= 10000);
	TestEqual(TEXT("5d2000 Total = Raw + 100"), R10k.Total, R10k.Raw264 + 100);
	return true;
}

#endif
