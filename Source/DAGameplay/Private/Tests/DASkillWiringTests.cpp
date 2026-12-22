// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Checks that skills are wired to the rest of the game: every weapon kind, preset recipe and player state agree with
// the skill presets. Needs the engine (it reads class defaults and creates transient recipe objects), so unlike
// DASkillTests.cpp it was not run in the stand-in build.
// Run: filter "DA.Gameplay.Skills.Wiring".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "DAPlayerState.h"
#include "Items/DAItemPresets.h"
#include "Items/DARecipeDefinition.h"
#include "Skills/DASkillActivities.h"
#include "Skills/DASkillComponent.h"
#include "Skills/DASkillLogic.h"
#include "Skills/DASkillPresets.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DASkillWiringTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	FDASkillCatalog MakePresetCatalog()
	{
		FDASkillCatalog Catalog;
		for (const FDASkillSpec& Spec : DASkillPresets::MakeAll())
		{
			Catalog.Add(Spec);
		}
		return Catalog;
	}
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillWiringWeaponsTest, "DA.Gameplay.Skills.Wiring.EveryWeaponKindHasASkill", DASkillWiringTests::TestFlags)
bool FDASkillWiringWeaponsTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DASkillWiringTests::MakePresetCatalog();
	const UEnum* Kinds = StaticEnum<EDAWeaponKind>();
	for (int32 Index = 0; Index < Kinds->NumEnums() - 1; ++Index)
	{
		const EDAWeaponKind Kind = static_cast<EDAWeaponKind>(Kinds->GetValueByIndex(Index));
		const FName Activity = DASkillActivities::ForWeapon(Kind);
		TestEqual(FString::Printf(TEXT("%s trained by one skill"), *Activity.ToString()),
			Catalog.FindMatches(MakeArrayView(&Activity, 1)).Num(), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillWiringRecipesTest, "DA.Gameplay.Skills.Wiring.EveryPresetRecipeHasASkill", DASkillWiringTests::TestFlags)
bool FDASkillWiringRecipesTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DASkillWiringTests::MakePresetCatalog();
	for (const FName RecipeId : DAItemPresets::GetRecipeIds())
	{
		const UDARecipeDefinition* Recipe = DAItemPresets::CreateRecipe(RecipeId, GetTransientPackage());
		if (!TestNotNull(FString::Printf(TEXT("%s builds"), *RecipeId.ToString()), Recipe))
		{
			continue;
		}
		const TArray<FName> Activities = DASkillActivities::ForRecipe(*Recipe);
		TestEqual(FString::Printf(TEXT("%s trained by one skill"), *RecipeId.ToString()), Catalog.FindMatches(Activities).Num(), 1);
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillWiringCraftLadderTest, "DA.Gameplay.Skills.Wiring.CraftersNeverRunOutOfWork", DASkillWiringTests::TestFlags)
bool FDASkillWiringCraftLadderTest::RunTest(const FString& Parameters)
{
	const FDASkillCatalog Catalog = DASkillWiringTests::MakePresetCatalog();
	const FDASkillRules Rules;

	struct FWork
	{
		FName SkillId;
		float Challenge = 0.f;
		int32 Gate = 0;
	};
	TArray<FWork> Work;
	// A package of its own: a preset must not be created twice under one outer, and the test above uses the transient one.
	const FString PackageName = FString::Printf(TEXT("/Temp/DASkillWiring_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
	const TStrongObjectPtr<UPackage> Package(CreatePackage(*PackageName));
	Package->SetFlags(RF_Transient);
	for (const FName RecipeId : DAItemPresets::GetRecipeIds())
	{
		const UDARecipeDefinition* Recipe = DAItemPresets::CreateRecipe(RecipeId, Package.Get());
		const TArray<FDASkillCatalog::FMatch> Matches = Recipe ? Catalog.FindMatches(DASkillActivities::ForRecipe(*Recipe)) : TArray<FDASkillCatalog::FMatch>();
		if (Matches.Num() != 1)
		{
			continue; // EveryPresetRecipeHasASkill reports it.
		}
		FWork& Entry = Work.AddDefaulted_GetRef();
		Entry.SkillId = Matches[0].Spec->SkillId;
		Entry.Challenge = Recipe->CraftSeconds * Rules.ChallengePerCraftSecond;
		Entry.Gate = Recipe->RequiredSkillLevel;
		// A recipe gated on a skill it doesn't train could never be worked towards.
		TestTrue(FString::Printf(TEXT("%s is gated on the skill it trains, or not at all"), *RecipeId.ToString()),
			Recipe->RequiredSkill.IsNone() ? Recipe->RequiredSkillLevel == 0 : Recipe->RequiredSkill == Entry.SkillId);
	}

	// At every level up to well past mastery there is a recipe the crafter may make that still teaches a fair share.
	for (const TCHAR* Skill : {TEXT("Skill_Smithing"), TEXT("Skill_Leatherworking"), TEXT("Skill_Woodworking"), TEXT("Skill_Cooking")})
	{
		const FName SkillId(Skill);
		for (int32 Level = 1; Level <= 150; ++Level)
		{
			float Best = 0.f;
			for (const FWork& Entry : Work)
			{
				if (Entry.SkillId == SkillId && Level >= Entry.Gate)
				{
					Best = FMath::Max(Best, FDASkillLogic::ChallengeMultiplier(Rules, Level, Entry.Challenge, 100));
				}
			}
			if (Best < 0.25f)
			{
				AddError(FString::Printf(TEXT("%s has nothing worth making at level %d (best %.2f)"), Skill, Level, Best));
				break;
			}
		}
	}
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDASkillWiringPlayerStateTest, "DA.Gameplay.Skills.Wiring.PlayerStateHasSkills", DASkillWiringTests::TestFlags)
bool FDASkillWiringPlayerStateTest::RunTest(const FString& Parameters)
{
	const ADAPlayerState* Defaults = GetDefault<ADAPlayerState>();
	const UDASkillComponent* Skills = Defaults ? Defaults->GetSkillComponent() : nullptr;
	if (TestNotNull(TEXT("Player state has a skill component"), Skills))
	{
		TestTrue(TEXT("It replicates"), Skills->GetIsReplicated());
		TestEqual(TEXT("A fresh player is level 1 in everything"), Skills->GetSkillLevel(FName(TEXT("Skill_Swords"))), 1);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
