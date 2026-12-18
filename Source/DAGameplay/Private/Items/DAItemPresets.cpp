// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAItemPresets.h"
#include "Items/DAEquipmentTags.h"
#include "Items/DAItemDefinition.h"
#include "Items/DAItemTags.h"
#include "Items/DARecipeDefinition.h"

namespace DAItemPresetsPrivate
{
	struct FItemSpec
	{
		const TCHAR* Id;
		const TCHAR* Name;
		const TCHAR* Description;
		int32 MaxStack;
		float Weight;
		TArray<FGameplayTag> Tags;
		FGameplayTag EquipSlot;
		bool bWeapon = false;
		EDAWeaponKind WeaponKind = EDAWeaponKind::Unarmed;
		EDAArmourClass Armour = EDAArmourClass::None;
		/** World hours before a stack goes bad. 0 = keeps forever. */
		float SpoilHours = 0.f;
		const TCHAR* SpoilsInto = nullptr;
	};

	struct FRecipeSpec
	{
		const TCHAR* Id;
		const TCHAR* Name;
		TArray<TPair<const TCHAR*, int32>> Inputs;
		TArray<TPair<const TCHAR*, int32>> Outputs;
		float CraftSeconds;
	};

	const TArray<FItemSpec>& Items()
	{
		using namespace DAItemTags;
		static const TArray<FItemSpec> Specs = {
			// ---- Animal goods (butchery) ----
			{TEXT("Item_RawMeat"), TEXT("Raw Meat"), TEXT("Fresh from the carcass. Cook or salt it before it turns."), 20, 0.5f, {Item_Food, Item_Food_Meat}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 24.f, TEXT("Item_SpoiledMeat")},
			{TEXT("Item_Hide"), TEXT("Hide"), TEXT("An untanned skin. A tanner turns two into leather."), 10, 2.f, {Item_Material, Item_Material_Animal}},
			{TEXT("Item_Fur"), TEXT("Fur Pelt"), TEXT("A thick pelt, prized by furriers and the cold."), 10, 2.5f, {Item_Material, Item_Material_Animal}},
			{TEXT("Item_Bone"), TEXT("Bone"), TEXT("Good for arrowheads, glue and needles."), 30, 0.4f, {Item_Material, Item_Material_Animal}},
			{TEXT("Item_Sinew"), TEXT("Sinew"), TEXT("Dried tendon. Bowstrings and bindings."), 30, 0.1f, {Item_Material, Item_Material_Animal}},
			{TEXT("Item_Antler"), TEXT("Antler"), TEXT("Hard, light, and carved into handles and charms."), 10, 1.f, {Item_Material, Item_Material_Animal}},

			// ---- Food ----
			{TEXT("Item_CookedMeat"), TEXT("Roast Meat"), TEXT("Hot and filling. Keeps a few days."), 20, 0.4f, {Item_Food, Item_Food_Meat}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 72.f, TEXT("Item_SpoiledMeat")},
			{TEXT("Item_SaltedMeat"), TEXT("Salt Meat"), TEXT("Packed in salt. Keeps a season."), 20, 0.4f, {Item_Food, Item_Food_Meat}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 24.f * 90.f, TEXT("Item_SpoiledMeat")},
			{TEXT("Item_SpoiledMeat"), TEXT("Spoiled Meat"), TEXT("Gone green. Only the desperate, or the dogs."), 20, 0.4f, {Item_Spoiled}},

			// ---- Farm produce (DALivelihoods farming): grown and raised by NPCs, eaten, fed to animals and sold ----
			{TEXT("Item_Grain"), TEXT("Grain"), TEXT("Threshed wheat. Bake it, or feed it to the hens."), 50, 0.2f, {Item_Food}},
			{TEXT("Item_Turnip"), TEXT("Turnip"), TEXT("Hardy and plain. Keeps a while in a cool cellar."), 30, 0.4f, {Item_Food}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 24.f * 20.f, nullptr},
			{TEXT("Item_Cabbage"), TEXT("Cabbage"), TEXT("A tight green head from a cottage patch."), 20, 0.8f, {Item_Food}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 24.f * 10.f, nullptr},
			{TEXT("Item_Egg"), TEXT("Egg"), TEXT("Brown, still warm from the coop."), 30, 0.05f, {Item_Food}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 24.f * 14.f, nullptr},
			{TEXT("Item_GoatMilk"), TEXT("Goat Milk"), TEXT("A skin of fresh milk. Turns within a couple of days."), 10, 1.f, {Item_Food}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 48.f, nullptr},
			{TEXT("Item_Bread"), TEXT("Loaf of Bread"), TEXT("Dense, dark and filling. Stale in a few days."), 20, 0.5f, {Item_Food}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 24.f * 4.f, nullptr},

			// ---- Gathered ----
			{TEXT("Item_Log"), TEXT("Log"), TEXT("A length of felled timber."), 20, 4.f, {Item_Material, Item_Material_Wood}},
			{TEXT("Item_Stone"), TEXT("Stone"), TEXT("Quarried rough stone."), 20, 5.f, {Item_Material, Item_Material_Stone}},
			{TEXT("Item_IronOre"), TEXT("Iron Ore"), TEXT("Rust-red rock with iron in it."), 20, 3.f, {Item_Material, Item_Material_Metal}},
			{TEXT("Item_Herbs"), TEXT("Wild Herbs"), TEXT("A bundle of useful green things. Wilts within days."), 30, 0.1f, {Item_Material, Item_Material_Herb}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 96.f, nullptr},
			{TEXT("Item_Salt"), TEXT("Salt"), TEXT("Rock salt. Keeps meat, and is worth carrying."), 50, 0.2f, {Item_Material, Item_Material_Stone}},

			// ---- Worked ----
			{TEXT("Item_Plank"), TEXT("Plank"), TEXT("Sawn timber."), 40, 1.5f, {Item_Material, Item_Material_Wood}},
			{TEXT("Item_IronIngot"), TEXT("Iron Ingot"), TEXT("Smelted iron, ready for the forge."), 20, 2.f, {Item_Material, Item_Material_Metal}},
			{TEXT("Item_Leather"), TEXT("Leather"), TEXT("Tanned hide."), 20, 1.f, {Item_Material, Item_Material_Animal}},
			{TEXT("Item_Arrow"), TEXT("Arrow"), TEXT("Bone-tipped. A bow uses one per shot."), 100, 0.05f, {Item_Ammo}},

			// ---- Weapons ----
			{TEXT("Item_Dagger"), TEXT("Dagger"), TEXT("Quick and cheap on stamina; short reach. Good for skinning."), 1, 1.f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Dagger},
			{TEXT("Item_Sword"), TEXT("Arming Sword"), TEXT("The all-rounder. Struggles against mail and plate."), 1, 3.f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Sword},
			{TEXT("Item_Axe"), TEXT("Bearded Axe"), TEXT("Slow, heavy blows. Fells trees as well as men."), 1, 4.f, {Item_Gear_Weapon, Item_Tool_Woodcutting}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Axe},
			{TEXT("Item_Spear"), TEXT("Boar Spear"), TEXT("Long reach; finds the gaps in leather and mail."), 1, 3.5f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Spear},
			{TEXT("Item_Bow"), TEXT("Hunting Bow"), TEXT("Shoots arrows from your pack. The hunter's weapon."), 1, 1.5f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Bow},
			{TEXT("Item_Pickaxe"), TEXT("Pickaxe"), TEXT("For rock and ore. A poor weapon, but a weapon."), 1, 4.f, {Item_Gear_Weapon, Item_Tool_Mining}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Axe},
			{TEXT("Item_Staff"), TEXT("Quarterstaff"), TEXT("Ash, iron-shod. Blunt blows that ring plate."), 1, 2.5f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Staff},

			// ---- Armour ----
			{TEXT("Item_Robe"), TEXT("Wool Robe"), TEXT("Warm, cheap, and no help in a fight."), 1, 1.5f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_Chest, false, EDAWeaponKind::Unarmed, EDAArmourClass::Cloth},
			{TEXT("Item_LeatherJerkin"), TEXT("Leather Jerkin"), TEXT("Hardened leather. Light and quiet."), 1, 5.f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_Chest, false, EDAWeaponKind::Unarmed, EDAArmourClass::Leather},
			{TEXT("Item_MailShirt"), TEXT("Mail Shirt"), TEXT("Riveted rings. Turns edges; a spear still finds a way."), 1, 12.f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_Chest, false, EDAWeaponKind::Unarmed, EDAArmourClass::Mail},
			{TEXT("Item_PlateCuirass"), TEXT("Plate Cuirass"), TEXT("A lord's armour. Fear the hammer, not the sword."), 1, 18.f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_Chest, false, EDAWeaponKind::Unarmed, EDAArmourClass::Plate},
		};
		return Specs;
	}

	const TArray<FRecipeSpec>& Recipes()
	{
		static const TArray<FRecipeSpec> Specs = {
			{TEXT("Recipe_CookMeat"), TEXT("Roast Meat"), {{TEXT("Item_RawMeat"), 1}}, {{TEXT("Item_CookedMeat"), 1}}, 4.f},
			{TEXT("Recipe_SaltMeat"), TEXT("Salt Meat"), {{TEXT("Item_RawMeat"), 2}, {TEXT("Item_Salt"), 1}}, {{TEXT("Item_SaltedMeat"), 2}}, 6.f},
			{TEXT("Recipe_BakeBread"), TEXT("Bake Bread"), {{TEXT("Item_Grain"), 3}}, {{TEXT("Item_Bread"), 2}}, 5.f},
			{TEXT("Recipe_TanHide"), TEXT("Tan Hides"), {{TEXT("Item_Hide"), 2}}, {{TEXT("Item_Leather"), 1}}, 10.f},
			{TEXT("Recipe_SawPlanks"), TEXT("Saw Planks"), {{TEXT("Item_Log"), 1}}, {{TEXT("Item_Plank"), 2}}, 5.f},
			{TEXT("Recipe_SmeltIron"), TEXT("Smelt Iron"), {{TEXT("Item_IronOre"), 2}}, {{TEXT("Item_IronIngot"), 1}}, 8.f},
			{TEXT("Recipe_FletchArrows"), TEXT("Fletch Arrows"), {{TEXT("Item_Plank"), 1}, {TEXT("Item_Bone"), 1}}, {{TEXT("Item_Arrow"), 10}}, 5.f},
			{TEXT("Recipe_Dagger"), TEXT("Forge Dagger"), {{TEXT("Item_IronIngot"), 1}, {TEXT("Item_Leather"), 1}}, {{TEXT("Item_Dagger"), 1}}, 10.f},
			{TEXT("Recipe_Sword"), TEXT("Forge Arming Sword"), {{TEXT("Item_IronIngot"), 3}, {TEXT("Item_Leather"), 1}}, {{TEXT("Item_Sword"), 1}}, 20.f},
			{TEXT("Recipe_Axe"), TEXT("Forge Bearded Axe"), {{TEXT("Item_IronIngot"), 2}, {TEXT("Item_Plank"), 1}}, {{TEXT("Item_Axe"), 1}}, 15.f},
			{TEXT("Recipe_Pickaxe"), TEXT("Forge Pickaxe"), {{TEXT("Item_IronIngot"), 2}, {TEXT("Item_Plank"), 1}}, {{TEXT("Item_Pickaxe"), 1}}, 15.f},
			{TEXT("Recipe_Spear"), TEXT("Make Boar Spear"), {{TEXT("Item_IronIngot"), 1}, {TEXT("Item_Plank"), 2}}, {{TEXT("Item_Spear"), 1}}, 12.f},
			{TEXT("Recipe_Bow"), TEXT("Make Hunting Bow"), {{TEXT("Item_Plank"), 2}, {TEXT("Item_Sinew"), 2}}, {{TEXT("Item_Bow"), 1}}, 12.f},
			{TEXT("Recipe_Staff"), TEXT("Make Quarterstaff"), {{TEXT("Item_Plank"), 2}, {TEXT("Item_Antler"), 1}}, {{TEXT("Item_Staff"), 1}}, 8.f},
			{TEXT("Recipe_LeatherJerkin"), TEXT("Stitch Leather Jerkin"), {{TEXT("Item_Leather"), 4}, {TEXT("Item_Sinew"), 2}}, {{TEXT("Item_LeatherJerkin"), 1}}, 15.f},
			{TEXT("Recipe_MailShirt"), TEXT("Link Mail Shirt"), {{TEXT("Item_IronIngot"), 6}, {TEXT("Item_Leather"), 1}}, {{TEXT("Item_MailShirt"), 1}}, 30.f},
			{TEXT("Recipe_PlateCuirass"), TEXT("Forge Plate Cuirass"), {{TEXT("Item_IronIngot"), 10}, {TEXT("Item_Leather"), 2}}, {{TEXT("Item_PlateCuirass"), 1}}, 45.f},
		};
		return Specs;
	}

	TArray<FDAItemAmount> ToAmounts(const TArray<TPair<const TCHAR*, int32>>& Pairs)
	{
		TArray<FDAItemAmount> Out;
		for (const TPair<const TCHAR*, int32>& Pair : Pairs)
		{
			Out.Emplace(FName(Pair.Key), Pair.Value);
		}
		return Out;
	}
}

TArray<FName> DAItemPresets::GetItemIds()
{
	TArray<FName> Ids;
	for (const DAItemPresetsPrivate::FItemSpec& Spec : DAItemPresetsPrivate::Items())
	{
		Ids.Add(Spec.Id);
	}
	return Ids;
}

TArray<FName> DAItemPresets::GetRecipeIds()
{
	TArray<FName> Ids;
	for (const DAItemPresetsPrivate::FRecipeSpec& Spec : DAItemPresetsPrivate::Recipes())
	{
		Ids.Add(Spec.Id);
	}
	return Ids;
}

UDAItemDefinition* DAItemPresets::CreateItem(FName Id, UObject* Outer)
{
	const DAItemPresetsPrivate::FItemSpec* Spec = DAItemPresetsPrivate::Items().FindByPredicate(
		[Id](const DAItemPresetsPrivate::FItemSpec& Candidate) { return Id == FName(Candidate.Id); });
	if (!Spec || !Outer)
	{
		return nullptr;
	}
	// The object name is the item ID, so callers must not create the same preset twice under one Outer.
	UDAItemDefinition* Def = NewObject<UDAItemDefinition>(Outer, Id, RF_Transient);
	Def->DisplayName = FText::FromString(Spec->Name);
	Def->Description = FText::FromString(Spec->Description);
	Def->MaxStack = Spec->MaxStack;
	Def->Weight = Spec->Weight;
	for (const FGameplayTag& Tag : Spec->Tags)
	{
		Def->ItemTags.AddTag(Tag);
	}
	Def->EquipSlot = Spec->EquipSlot;
	Def->bIsWeapon = Spec->bWeapon;
	if (Spec->bWeapon)
	{
		Def->Weapon = FDAWeaponRules::MakePreset(Spec->WeaponKind);
		if (Id == FName(TEXT("Item_Pickaxe")))
		{
			// A tool first: an axe's timing, a point's damage type, less of it.
			Def->Weapon.DamageType = EDADamageType::Pierce;
			Def->Weapon.BaseDamage = 20.f;
		}
	}
	Def->ArmourClass = Spec->Armour;
	Def->SpoilsAfterWorldHours = Spec->SpoilHours;
	Def->SpoilsInto = Spec->SpoilsInto ? FName(Spec->SpoilsInto) : NAME_None;
	return Def;
}

UDARecipeDefinition* DAItemPresets::CreateRecipe(FName Id, UObject* Outer)
{
	const DAItemPresetsPrivate::FRecipeSpec* Spec = DAItemPresetsPrivate::Recipes().FindByPredicate(
		[Id](const DAItemPresetsPrivate::FRecipeSpec& Candidate) { return Id == FName(Candidate.Id); });
	if (!Spec || !Outer)
	{
		return nullptr;
	}
	UDARecipeDefinition* Def = NewObject<UDARecipeDefinition>(Outer, Id, RF_Transient);
	Def->DisplayName = FText::FromString(Spec->Name);
	Def->Inputs = DAItemPresetsPrivate::ToAmounts(Spec->Inputs);
	Def->Outputs = DAItemPresetsPrivate::ToAmounts(Spec->Outputs);
	Def->CraftSeconds = Spec->CraftSeconds;
	return Def;
}
