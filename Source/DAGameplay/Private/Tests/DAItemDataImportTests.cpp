// Copyright Raioix & Raiocore. All Rights Reserved 2026.

// World-content items (Content/DarkAge/Data/Items.json). Pure apart from reading that file.
// Run: Window > Test Automation, filter "DA.Gameplay.ItemData".

#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Items/DAEquipmentTags.h"
#include "Items/DAItemDataImport.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemPresets.h"
#include "Items/DAItemTags.h"
#include "UObject/Package.h"
#include "UObject/StrongObjectPtr.h"

namespace DAItemDataImportTests
{
	constexpr EAutomationTestFlags ItemImportTestFlags = EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter;

	const TCHAR* const SampleJson = TEXT(R"([
		{"Id":"Item_TestSpear","Name":"Test Spear","Description":"Long.","MaxStack":1,"Weight":3.5,
		 "Tags":["Item.Gear.Weapon","Item.Not.A.Tag"],"EquipSlot":"Equip.Slot.MainHand","WeaponKind":"Spear",
		 "DamageType":"Pierce","DamageScale":1.2,"SpeedScale":1.1,"ReachScale":1.2,"ArmourClass":"None","SpoilHours":0},
		{"Id":"Item_TestMail","Name":"Test Mail","EquipSlot":"Equip.Slot.Chest","ArmourClass":"Mail","Tags":["Item.Gear.Armour"]},
		{"Id":"Item_TestHam","Name":"Test Ham","MaxStack":20,"Tags":["Item.Food","Item.Food.Meat"],"SpoilHours":1440},
		{"Name":"No id, dropped"}
	])");
}

using namespace DAItemDataImportTests;

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAItemDataParseTest, "DA.Gameplay.ItemData.ParsesRowsAndBuildsDefinitions", ItemImportTestFlags)
bool FDAItemDataParseTest::RunTest(const FString& Parameters)
{
	TArray<FDAItemDataRow> Rows;
	FString Error;
	if (!TestTrue(TEXT("Sample parses"), DAItemDataImport::ParseItemsJson(SampleJson, Rows, Error)) || !TestEqual(TEXT("Row with no Id dropped"), Rows.Num(), 3))
	{
		return false;
	}
	TestFalse(TEXT("Not JSON fails"), DAItemDataImport::ParseItemsJson(TEXT("{ not json"), Rows, Error));

	DAItemDataImport::ParseItemsJson(SampleJson, Rows, Error);
	TStrongObjectPtr<UPackage> Package(NewObject<UPackage>(nullptr, TEXT("/Temp/DAItemDataTests"), RF_Transient));

	UDAItemDefinition* Spear = DAItemDataImport::CreateItem(Rows[0], Package.Get());
	if (!TestNotNull(TEXT("Spear built"), Spear))
	{
		return false;
	}
	const FDAWeaponStats Preset = FDAWeaponRules::MakePreset(EDAWeaponKind::Spear);
	TestTrue(TEXT("Spear is a weapon"), Spear->bIsWeapon);
	TestEqual(TEXT("Main hand"), Spear->EquipSlot, DAEquipmentTags::Equip_Slot_MainHand.GetTag());
	TestEqual(TEXT("Pierce"), Spear->Weapon.DamageType, EDADamageType::Pierce);
	TestEqual(TEXT("Damage scaled from the spear preset"), Spear->Weapon.BaseDamage, Preset.BaseDamage * 1.2f, 0.01f);
	TestEqual(TEXT("Reach scaled"), Spear->Weapon.Reach, Preset.Reach * 1.2f, 0.01f);
	TestTrue(TEXT("Stats valid"), FDAWeaponRules::Validate(Spear->Weapon).IsEmpty());
	TestTrue(TEXT("Known tag kept"), Spear->ItemTags.HasTagExact(DAItemTags::Item_Gear_Weapon));
	TestEqual(TEXT("Unknown tag skipped"), Spear->ItemTags.Num(), 1);

	UDAItemDefinition* Mail = DAItemDataImport::CreateItem(Rows[1], Package.Get());
	TestFalse(TEXT("Mail is not a weapon"), Mail->bIsWeapon);
	TestEqual(TEXT("Mail class"), Mail->ArmourClass, EDAArmourClass::Mail);

	UDAItemDefinition* Ham = DAItemDataImport::CreateItem(Rows[2], Package.Get());
	TestTrue(TEXT("Ham perishes"), Ham->IsPerishable());
	TestEqual(TEXT("Ham stacks"), Ham->MaxStack, 20);
	TestFalse(TEXT("Ham cannot be worn"), Ham->IsEquippable());
	return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAItemDataProjectFileTest, "DA.Gameplay.ItemData.ProjectItemsAreValid", ItemImportTestFlags)
bool FDAItemDataProjectFileTest::RunTest(const FString& Parameters)
{
	const TArray<FDAItemDataRow> Rows = DAItemDataImport::LoadProjectItems();
	if (!TestTrue(TEXT("Items.json has the imported world items"), Rows.Num() >= 590))
	{
		return false;
	}
	TSet<FName> Ids;
	TSet<FName> PresetIds(DAItemPresets::GetItemIds());
	TStrongObjectPtr<UPackage> Package(NewObject<UPackage>(nullptr, TEXT("/Temp/DAItemDataProject"), RF_Transient));
	for (const FDAItemDataRow& Row : Rows)
	{
		TestFalse(*FString::Printf(TEXT("%s is unique"), *Row.Id.ToString()), Ids.Contains(Row.Id));
		Ids.Add(Row.Id);
		TestFalse(*FString::Printf(TEXT("%s does not shadow a code preset"), *Row.Id.ToString()), PresetIds.Contains(Row.Id));
		TestFalse(*FString::Printf(TEXT("%s has a name"), *Row.Id.ToString()), Row.Name.IsEmpty());
		if (Row.WeaponKind != EDAWeaponKind::Unarmed)
		{
			const FString Problem = FDAWeaponRules::Validate(DAItemDataImport::MakeWeaponStats(Row));
			TestTrue(*FString::Printf(TEXT("%s weapon stats valid: %s"), *Row.Id.ToString(), *Problem), Problem.IsEmpty());
		}
		UDAItemDefinition* Def = DAItemDataImport::CreateItem(Row, Package.Get());
		TestNotNull(*FString::Printf(TEXT("%s builds"), *Row.Id.ToString()), Def);
		if (Def && !Row.EquipSlot.IsEmpty())
		{
			TestTrue(*FString::Printf(TEXT("%s slot %s exists"), *Row.Id.ToString(), *Row.EquipSlot), Def->EquipSlot.IsValid());
		}
	}
	return true;
}

#endif
