// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Misc/AutomationTest.h"
#include "DACharacterBase.h"

#if WITH_DEV_AUTOMATION_TESTS

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDACombatFeelHooksTest, "DA.Characters.Combat.AnimationHooks",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FDACombatFeelHooksTest::RunTest(const FString& Parameters)
{
	const ADACharacterBase* Defaults = GetDefault<ADACharacterBase>();
	TestNotNull(TEXT("CharacterBase CDO exists"), Defaults);
	TestFalse(TEXT("Default character is not dead"), Defaults->IsDead());
	TestFalse(TEXT("Default character is not downed"), Defaults->IsDowned());
	TestNull(TEXT("HitReactionMontage defaults to null"), Defaults->HitReactionMontage.Get());
	TestNull(TEXT("PostureBreakMontage defaults to null"), Defaults->PostureBreakMontage.Get());
	TestNull(TEXT("DeathMontage defaults to null"), Defaults->DeathMontage.Get());
	return true;
}

#endif
