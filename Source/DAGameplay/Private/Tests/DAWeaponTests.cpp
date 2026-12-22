// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// Weapon and armour rules, and the code item/recipe presets. Pure: no world or actor.
// Run: Window > Test Automation, filter "DA.Gameplay.Weapons" or "DA.Gameplay.ItemPresets".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/DAEquipmentTags.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Items/DAItemTags.h"
#include "Items/DAItemTypes.h"
#include "Items/DARecipeDefinition.h"
#include "Items/DAWeaponTypes.h"
#include "Misc/Guid.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAWeaponTests
{
	constexpr EAutomationTestFlags TestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	/** Every preset item and recipe, in a throwaway package. */
	class FPresetCatalog : public FDAItemCatalog
	{
	public:
		FPresetCatalog()
		{
			const FString PackageName = FString::Printf(TEXT("/Temp/DAWeaponTest_%s"), *FGuid::NewGuid().ToString(EGuidFormats::Digits));
			Package.Reset(CreatePackage(*PackageName));
			Package->SetFlags(RF_Transient);
			for (const FName Id : DAItemPresets::GetItemIds())
			{
				Items.Add(Id, TStrongObjectPtr<UDAItemDefinition>(DAItemPresets::CreateItem(Id, Package.Get())));
			}
			for (const FName Id : DAItemPresets::GetRecipeIds())
			{
				Recipes.Add(Id, TStrongObjectPtr<UDARecipeDefinition>(DAItemPresets::CreateRecipe(Id, Package.Get())));
			}
		}

		virtual const UDAItemDefinition* FindItemDefinition(FName ItemId) const override
		{
			const TStrongObjectPtr<UDAItemDefinition>* Found = Items.Find(ItemId);
			return Found ? Found->Get() : nullptr;
		}

		virtual const UDARecipeDefinition* FindRecipeDefinition(FName RecipeId) const override
		{
			const TStrongObjectPtr<UDARecipeDefinition>* Found = Recipes.Find(RecipeId);
			return Found ? Found->Get() : nullptr;
		}

		TStrongObjectPtr<UPackage> Package;
		TMap<FName, TStrongObjectPtr<UDAItemDefinition>> Items;
		TMap<FName, TStrongObjectPtr<UDARecipeDefinition>> Recipes;
	};

	const EDAWeaponKind AllKinds[] = {EDAWeaponKind::Unarmed, EDAWeaponKind::Dagger, EDAWeaponKind::Sword, EDAWeaponKind::Axe,
		EDAWeaponKind::Spear, EDAWeaponKind::Bow, EDAWeaponKind::Staff};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeaponArmourMatrixTest, "DA.Gameplay.Weapons.ArmourMatrixFavoursTheRightTool", DAWeaponTests::TestFlags)
bool FDAWeaponArmourMatrixTest::RunTest(const FString& Parameters)
{
	using R = FDAWeaponRules;
	// Nothing is immune, nothing more than doubles.
	for (int32 Type = 0; Type <= static_cast<int32>(EDADamageType::Arcane); ++Type)
	{
		for (int32 Armour = 0; Armour <= static_cast<int32>(EDAArmourClass::Plate); ++Armour)
		{
			const float M = R::ArmourMultiplier(static_cast<EDADamageType>(Type), static_cast<EDAArmourClass>(Armour));
			TestTrue(*FString::Printf(TEXT("Multiplier %d/%d in (0, 2]"), Type, Armour), M > 0.f && M <= 2.f);
		}
	}
	TestTrue(TEXT("Blunt beats slash against plate"), R::ArmourMultiplier(EDADamageType::Blunt, EDAArmourClass::Plate) > R::ArmourMultiplier(EDADamageType::Slash, EDAArmourClass::Plate));
	TestTrue(TEXT("Pierce beats slash against mail"), R::ArmourMultiplier(EDADamageType::Pierce, EDAArmourClass::Mail) > R::ArmourMultiplier(EDADamageType::Slash, EDAArmourClass::Mail));
	TestTrue(TEXT("Slash beats blunt on bare skin"), R::ArmourMultiplier(EDADamageType::Slash, EDAArmourClass::None) > R::ArmourMultiplier(EDADamageType::Blunt, EDAArmourClass::None));
	TestEqual(TEXT("Arcane ignores plate"), R::ArmourMultiplier(EDADamageType::Arcane, EDAArmourClass::Plate), 1.f);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeaponPresetTradeoffTest, "DA.Gameplay.Weapons.PresetsAreValidAndTradeOff", DAWeaponTests::TestFlags)
bool FDAWeaponPresetTradeoffTest::RunTest(const FString& Parameters)
{
	for (const EDAWeaponKind Kind : DAWeaponTests::AllKinds)
	{
		const FDAWeaponStats S = FDAWeaponRules::MakePreset(Kind);
		TestEqual(*FString::Printf(TEXT("Preset %s validates"), *UEnum::GetValueAsString(Kind)), FDAWeaponRules::Validate(S), FString());
		TestTrue(TEXT("Preset keeps its kind"), S.Kind == Kind);
	}

	const FDAWeaponStats Dagger = FDAWeaponRules::MakePreset(EDAWeaponKind::Dagger);
	const FDAWeaponStats SwordStats = FDAWeaponRules::MakePreset(EDAWeaponKind::Sword);
	const FDAWeaponStats Axe = FDAWeaponRules::MakePreset(EDAWeaponKind::Axe);
	const FDAWeaponStats Spear = FDAWeaponRules::MakePreset(EDAWeaponKind::Spear);
	const FDAWeaponStats Bow = FDAWeaponRules::MakePreset(EDAWeaponKind::Bow);

	TestTrue(TEXT("Spear outreaches sword outreaches dagger"), Spear.Reach > SwordStats.Reach && SwordStats.Reach > Dagger.Reach);
	TestTrue(TEXT("Dagger is the fastest melee swing"), Dagger.SwingDuration < SwordStats.SwingDuration && Dagger.SwingDuration < Axe.SwingDuration);
	TestTrue(TEXT("Axe hits hardest but costs most stamina"), Axe.BaseDamage > SwordStats.BaseDamage && Axe.StaminaCost > SwordStats.StaminaCost);
	TestTrue(TEXT("Bow is ranged and uses arrows"), Bow.bRanged && Bow.AmmoItemId == FName(TEXT("Item_Arrow")));

	// No melee weapon is simply better: damage per second stays within 30% across the kinds.
	float MinDps = TNumericLimits<float>::Max();
	float MaxDps = 0.f;
	for (const EDAWeaponKind Kind : {EDAWeaponKind::Dagger, EDAWeaponKind::Sword, EDAWeaponKind::Axe, EDAWeaponKind::Spear, EDAWeaponKind::Staff})
	{
		const float Dps = FDAWeaponRules::MakePreset(Kind).DamagePerSecond();
		MinDps = FMath::Min(MinDps, Dps);
		MaxDps = FMath::Max(MaxDps, Dps);
	}
	TestTrue(*FString::Printf(TEXT("Melee DPS spread %.1f..%.1f within 30%%"), MinDps, MaxDps), MaxDps <= MinDps * 1.3f);

	FDAWeaponStats Bad = SwordStats;
	Bad.SwingDuration = Bad.HitDelay * 0.5f;
	TestFalse(TEXT("Swing shorter than its hit delay is rejected"), FDAWeaponRules::Validate(Bad).IsEmpty());
	Bad = SwordStats;
	Bad.AmmoItemId = TEXT("Item_Arrow");
	TestFalse(TEXT("Melee weapon with ammo is rejected"), FDAWeaponRules::Validate(Bad).IsEmpty());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeaponTagsTest, "DA.Gameplay.Weapons.TagsRoundTrip", DAWeaponTests::TestFlags)
bool FDAWeaponTagsTest::RunTest(const FString& Parameters)
{
	for (const EDADamageType Type : {EDADamageType::Slash, EDADamageType::Pierce, EDADamageType::Blunt, EDADamageType::Arcane})
	{
		FGameplayTagContainer Tags;
		Tags.AddTag(FDAWeaponRules::DamageTypeTag(Type));
		EDADamageType Found = EDADamageType::Arcane;
		TestTrue(TEXT("Damage type found"), FDAWeaponRules::FindDamageType(Tags, Found));
		TestTrue(TEXT("Damage type round-trips"), Found == Type);
	}
	EDADamageType Unused;
	TestFalse(TEXT("No damage type in empty tags"), FDAWeaponRules::FindDamageType(FGameplayTagContainer(), Unused));

	FGameplayTagContainer Worn;
	Worn.AddTag(FDAWeaponRules::ArmourClassTag(EDAArmourClass::Leather));
	Worn.AddTag(FDAWeaponRules::ArmourClassTag(EDAArmourClass::Mail));
	TestTrue(TEXT("Heaviest armour tag wins"), FDAWeaponRules::ArmourFromTags(Worn) == EDAArmourClass::Mail);
	TestTrue(TEXT("No armour tags = None"), FDAWeaponRules::ArmourFromTags(FGameplayTagContainer()) == EDAArmourClass::None);
	TestFalse(TEXT("None has no tag"), FDAWeaponRules::ArmourClassTag(EDAArmourClass::None).IsValid());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAWeaponHeaviestArmourTest, "DA.Gameplay.Weapons.HeaviestWornArmour", DAWeaponTests::TestFlags)
bool FDAWeaponHeaviestArmourTest::RunTest(const FString& Parameters)
{
	DAWeaponTests::FPresetCatalog Catalog;
	const TArray<FName> Worn = {TEXT("Item_Robe"), NAME_None, TEXT("Item_MailShirt"), TEXT("Item_Sword"), TEXT("Item_NotAnItem")};
	TestTrue(TEXT("Mail over a robe"), FDAWeaponRules::HeaviestArmour(Catalog, Worn) == EDAArmourClass::Mail);
	TestTrue(TEXT("Nothing worn"), FDAWeaponRules::HeaviestArmour(Catalog, TArray<FName>()) == EDAArmourClass::None);
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAItemPresetsConsistentTest, "DA.Gameplay.ItemPresets.ItemsAndRecipesAreConsistent", DAWeaponTests::TestFlags)
bool FDAItemPresetsConsistentTest::RunTest(const FString& Parameters)
{
	DAWeaponTests::FPresetCatalog Catalog;
	TestTrue(TEXT("Has items"), Catalog.Items.Num() >= 20);
	TestEqual(TEXT("No duplicate item IDs"), Catalog.Items.Num(), DAItemPresets::GetItemIds().Num());

	for (const TPair<FName, TStrongObjectPtr<UDAItemDefinition>>& Pair : Catalog.Items)
	{
		const UDAItemDefinition* Def = Pair.Value.Get();
		if (!TestNotNull(*FString::Printf(TEXT("%s created"), *Pair.Key.ToString()), Def))
		{
			continue;
		}
		TestTrue(TEXT("Item ID is the object name"), Def->GetItemId() == Pair.Key);
		TestTrue(*FString::Printf(TEXT("%s has a name"), *Pair.Key.ToString()), !Def->DisplayName.IsEmpty());
		TestTrue(TEXT("MaxStack >= 1"), Def->MaxStack >= 1);
		if (Def->bIsWeapon)
		{
			TestEqual(*FString::Printf(TEXT("%s weapon validates"), *Pair.Key.ToString()), FDAWeaponRules::Validate(Def->Weapon), FString());
			TestTrue(TEXT("Weapons go in the main hand"), Def->EquipSlot == DAEquipmentTags::Equip_Slot_MainHand);
			if (!Def->Weapon.AmmoItemId.IsNone())
			{
				TestNotNull(TEXT("Ammo item exists"), Catalog.FindItemDefinition(Def->Weapon.AmmoItemId));
			}
		}
		if (!Def->SpoilsInto.IsNone())
		{
			TestTrue(TEXT("Only perishables name a spoiled form"), Def->IsPerishable());
			TestNotNull(*FString::Printf(TEXT("%s spoils into a known item"), *Pair.Key.ToString()), Catalog.FindItemDefinition(Def->SpoilsInto));
		}
	}

	for (const TPair<FName, TStrongObjectPtr<UDARecipeDefinition>>& Pair : Catalog.Recipes)
	{
		const UDARecipeDefinition* Recipe = Pair.Value.Get();
		if (!TestNotNull(TEXT("Recipe created"), Recipe))
		{
			continue;
		}
		TestTrue(*FString::Printf(TEXT("%s is well formed"), *Pair.Key.ToString()), Recipe->IsWellFormed());
		for (const FDAItemAmount& Amount : Recipe->Inputs)
		{
			TestNotNull(*FString::Printf(TEXT("%s input %s exists"), *Pair.Key.ToString(), *Amount.GetItemId().ToString()), Catalog.FindItemDefinition(Amount.GetItemId()));
		}
		for (const FDAItemAmount& Amount : Recipe->Outputs)
		{
			TestNotNull(*FString::Printf(TEXT("%s output %s exists"), *Pair.Key.ToString(), *Amount.GetItemId().ToString()), Catalog.FindItemDefinition(Amount.GetItemId()));
		}
	}

	// Every weapon can be made, so the hunting -> crafting -> fighting loop closes.
	for (const FName WeaponId : {FName(TEXT("Item_Dagger")), FName(TEXT("Item_Sword")), FName(TEXT("Item_Axe")), FName(TEXT("Item_Spear")), FName(TEXT("Item_Bow")), FName(TEXT("Item_Staff"))})
	{
		bool bCraftable = false;
		for (const TPair<FName, TStrongObjectPtr<UDARecipeDefinition>>& Pair : Catalog.Recipes)
		{
			for (const FDAItemAmount& Amount : Pair.Value->Outputs)
			{
				bCraftable |= Amount.GetItemId() == WeaponId;
			}
		}
		TestTrue(*FString::Printf(TEXT("%s has a recipe"), *WeaponId.ToString()), bCraftable);
	}
	return true;
}

#endif // WITH_DEV_AUTOMATION_TESTS
