// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Boss posture and heavy attacks on the code presets. Run: Automation RunTests DA.Encounters.CombatWeight

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Boss/DABossDefinition.h"
#include "Enemies/DAEnemyCombatWeight.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"

namespace DAEnemyCombatWeightTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABossPostureTest, "DA.Encounters.CombatWeight.BossesAreHardToBreak", DAEnemyCombatWeightTests::Flags)
bool FDABossPostureTest::RunTest(const FString& Parameters)
{
	const UDAEnemyDefinition* Wolf = DAEnemyPresets::FindPreset(TEXT("Enemy_Wolf"));
	const float Ordinary = Wolf ? Wolf->MaxPosture : 100.f;
	float Highest = 0.f;
	FName HighestId;
	for (const FName Id : DAEnemyPresets::GetBossIds())
	{
		const UDABossDefinition* Boss = Cast<UDABossDefinition>(DAEnemyPresets::FindPreset(Id));
		if (!TestNotNull(*Id.ToString(), Boss))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s takes at least three times an ordinary enemy's posture"), *Id.ToString()), Boss->MaxPosture >= Ordinary * 3.f);
		TestTrue(*FString::Printf(TEXT("%s has a heavy attack"), *Id.ToString()), Boss->Attacks.ContainsByPredicate([](const FDAEnemyAttack& A) { return A.bHeavy; }));
		if (Boss->MaxPosture > Highest)
		{
			Highest = Boss->MaxPosture;
			HighestId = Id;
		}
	}
	TestEqual(TEXT("The Knot at the Graft-Stone is the hardest to rock"), HighestId, FName(TEXT("Boss_GraftKnot")));
	TestTrue(TEXT("Ordinary enemies keep the default"), Ordinary > 0.f && DAEnemyCombatWeight::GetPresetPosture(TEXT("Enemy_Wolf")) < 0.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAHeavyAttacksTest, "DA.Encounters.CombatWeight.HeavyHitsAreSlowToCome", DAEnemyCombatWeightTests::Flags)
bool FDAHeavyAttacksTest::RunTest(const FString& Parameters)
{
	TSet<FName> NamesSeen;
	for (const FName Id : DAEnemyPresets::GetAllIds())
	{
		const UDAEnemyDefinition* Def = DAEnemyPresets::FindPreset(Id);
		if (!Def)
		{
			continue;
		}
		for (const FDAEnemyAttack& Attack : Def->Attacks)
		{
			NamesSeen.Add(Attack.Name);
			TestEqual(*FString::Printf(TEXT("%s/%s heavy flag follows the table"), *Id.ToString(), *Attack.Name.ToString()),
				Attack.bHeavy, DAEnemyCombatWeight::GetHeavyAttackNames().Contains(Attack.Name));
			if (Attack.bHeavy)
			{
				TestTrue(*FString::Printf(TEXT("%s/%s: a heavy hit telegraphs for at least 0.8s"), *Id.ToString(), *Attack.Name.ToString()),
					Attack.WindupSeconds >= 0.8f);
			}
		}
	}
	for (const FName Name : DAEnemyCombatWeight::GetHeavyAttackNames())
	{
		TestTrue(*FString::Printf(TEXT("Heavy name '%s' is used by some preset"), *Name.ToString()), NamesSeen.Contains(Name));
	}
	return true;
}

#endif
