// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Damage types of enemy attacks and what the code presets resist. Run: Automation RunTests DA.Encounters.DamageTypes

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Combat/DADamageTypes.h"
#include "Enemies/DAEnemyDamageTypes.h"
#include "Enemies/DAEnemyDefinition.h"
#include "Enemies/DAEnemyPresets.h"

namespace DAEnemyDamageTypeTests
{
	constexpr EAutomationTestFlags Flags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEnemyAttackTypesTest, "DA.Encounters.DamageTypes.EveryPresetAttackHasOne", DAEnemyDamageTypeTests::Flags)
bool FDAEnemyAttackTypesTest::RunTest(const FString& Parameters)
{
	for (const FName Id : DAEnemyPresets::GetAllIds())
	{
		const UDAEnemyDefinition* Def = DAEnemyPresets::FindPreset(Id);
		if (!TestNotNull(*Id.ToString(), Def))
		{
			continue;
		}
		for (const FDAEnemyAttack& Attack : Def->Attacks)
		{
			const FString Label = FString::Printf(TEXT("%s/%s"), *Id.ToString(), *Attack.Name.ToString());
			TestTrue(*FString::Printf(TEXT("%s is in the damage type table"), *Label), DAEnemyDamageTypes::Knows(Attack.Name));
			TestEqual(*FString::Printf(TEXT("%s validates"), *Label), Attack.Validate(), FString());
			if (Def->bRootrotTouched)
			{
				TestTrue(*FString::Printf(TEXT("%s carries the rot"), *Label), Attack.DamageType == EDADamageType::Rot
					|| (Attack.MinorDamageType == EDADamageType::Rot && Attack.MinorDamageShare > 0.f));
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAEnemyResistancesTest, "DA.Encounters.DamageTypes.CreaturesResistByNature", DAEnemyDamageTypeTests::Flags)
bool FDAEnemyResistancesTest::RunTest(const FString& Parameters)
{
	// Against the starting numbers, not the project's, so retuning in Project Settings can't fail this.
	const FDADamageTypeSettings Settings;
	auto Resist = [&Settings](const UDAEnemyDefinition& Def)
	{
		const FName Names[] = {Def.GetEnemyId(), Def.bRootrotTouched ? DAEnemyPresets::RootrotFaction : FName(), Def.Faction};
		return FDADamageRules::CreatureResistances(Def.ArmourClass, Def.BodySurface, Names, Def.Resistances, Settings);
	};
	for (const FName Id : DAEnemyPresets::GetAllIds())
	{
		const UDAEnemyDefinition* Def = DAEnemyPresets::FindPreset(Id);
		if (Def && Def->bRootrotTouched)
		{
			TestTrue(*FString::Printf(TEXT("%s resists rot"), *Id.ToString()), Resist(*Def).Rot >= 50.f);
			TestTrue(*FString::Printf(TEXT("%s fears fire"), *Id.ToString()), Resist(*Def).Fire < 0.f);
		}
	}
	for (const TCHAR* Id : {TEXT("Enemy_Skeleton"), TEXT("Enemy_Barrow_Warrior")})
	{
		const UDAEnemyDefinition* Skeleton = DAEnemyPresets::FindPreset(Id);
		if (TestNotNull(Id, Skeleton))
		{
			const FDADamageResistances Bones = Resist(*Skeleton);
			TestTrue(*FString::Printf(TEXT("%s resists piercing"), Id), Bones.Pierce >= 40.f);
			TestTrue(*FString::Printf(TEXT("%s breaks under weight"), Id), Bones.Blunt < 0.f);
		}
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
