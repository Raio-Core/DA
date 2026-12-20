// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "Combat/DACombatTuning.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatBlockMitigationTest, "DA.Gameplay.Combat.BlockMitigation",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatBlockMitigationTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	const FDADefenseResolution Res = FDACombatRules::ResolveDefense(
		40.f, false, false, true, false, 100.f, 50.f, Tuning);

	TestTrue(TEXT("Blocked flag is set"), Res.bBlocked);
	TestFalse(TEXT("Not parried"), Res.bParried);
	TestFalse(TEXT("Posture holds on first light hit"), Res.bPostureBroken);
	TestEqual(TEXT("75% damage mitigated (40 -> 10)"), Res.FinalHealthDamage, 10.f);
	TestEqual(TEXT("Light posture damage applied"), Res.DefenderPostureDamage, 15.f);
	TestEqual(TEXT("Block stamina cost applied"), Res.DefenderStaminaCost, 12.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatParryTest, "DA.Gameplay.Combat.ParryNegatesDamageAndCountersPosture",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatParryTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	const FDADefenseResolution Res = FDACombatRules::ResolveDefense(
		60.f, false, true, true, true, 100.f, 50.f, Tuning);

	TestTrue(TEXT("Parry succeeded"), Res.bParried);
	TestFalse(TEXT("Parry bypasses regular block cost"), Res.bBlocked);
	TestEqual(TEXT("Parry negates all HP damage"), Res.FinalHealthDamage, 0.f);
	TestEqual(TEXT("Parry deals counter posture damage to attacker"), Res.AttackerPostureDamage, 45.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatPostureBreakTest, "DA.Gameplay.Combat.PostureBreakThreshold",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatPostureBreakTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	const FDADefenseResolution Res = FDACombatRules::ResolveDefense(
		50.f, false, false, true, true, 20.f, 40.f, Tuning);

	TestTrue(TEXT("Heavy attack breaks remaining 20 posture"), Res.bPostureBroken);
	TestEqual(TEXT("Guard-break leaks full unmitigated damage"), Res.FinalHealthDamage, 50.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatHeavyScalingTest, "DA.Gameplay.Combat.HeavyAttackScaling",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatHeavyScalingTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	FDAWeaponStats Light;
	Light.BaseDamage = 20.f;
	Light.StaminaCost = 10.f;
	Light.HitDelay = 0.3f;
	Light.SwingDuration = 0.6f;

	const FDAWeaponStats Heavy = FDACombatRules::ComputeHeavyStats(Light, Tuning);
	TestEqual(TEXT("Heavy damage scales x1.65"), Heavy.BaseDamage, 33.f);
	TestEqual(TEXT("Heavy stamina scales x1.75"), Heavy.StaminaCost, 17.5f);
	TestTrue(TEXT("Heavy swing duration scales slower"), Heavy.SwingDuration > Light.SwingDuration);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatDownedDefaultsTest, "DA.Gameplay.Combat.DownedAndReviveDefaults",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FDACombatDownedDefaultsTest::RunTest(const FString& Parameters)
{
	FDACombatTuningSettings Tuning;
	TestEqual(TEXT("Downed timer matches 20s GDD spec"), Tuning.DownedDurationSeconds, 20.f);
	TestTrue(TEXT("Revive fraction is positive and <= 1"), Tuning.ReviveHealthFraction > 0.f && Tuning.ReviveHealthFraction <= 1.f);
	return true;
}

#endif
