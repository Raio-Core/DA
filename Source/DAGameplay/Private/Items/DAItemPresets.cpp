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

			// ---- The Rootrot (dropped by Rootrot enemies; see DAEnemyPresets) ----
			{TEXT("Item_PaleRoot"), TEXT("Pale Root"), TEXT("A length of severed Rootrot root, thick as a wrist and cold to the touch. Burn it, or sell it to those who do."), 20, 1.f, {Item_Material, Item_Material_Rootrot}},
			{TEXT("Item_GreySap"), TEXT("Grey Water"), TEXT("Bitter grey sap bled from a cut root. It kills the grass where it falls. In a salve it heals; in a well it kills."), 10, 0.5f, {Item_Material, Item_Material_Rootrot}},
			{TEXT("Item_BlightedMeat"), TEXT("Grey-Veined Meat"), TEXT("Flesh from a rootsick beast, grey-veined and bitter. Even the dogs will not eat it."), 20, 0.5f, {Item_Spoiled, Item_Material_Rootrot}},
			{TEXT("Item_BlightedHide"), TEXT("Grey-Veined Hide"), TEXT("The skin of a rootsick beast. Scrubbed with salt, three of them will still tan into leather."), 10, 2.f, {Item_Material, Item_Material_Animal, Item_Material_Rootrot}},
			{TEXT("Item_RootWardensTally"), TEXT("Root-Warden's Tally"), TEXT("A notched hazel stick sealed with an old warden's mark. Under the Warden's Way, no gate or well may be shut against it."), 1, 0.1f, {}},
			{TEXT("Item_GraftingKnife"), TEXT("Root-Reeve's Grafting Knife"), TEXT("Ironhold steel, hooked at the tip, made to bite living root. It bites other things as well."), 1, 0.8f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Dagger},
			{TEXT("Item_RootHook"), TEXT("Root-Cutter's Hook"), TEXT("A long-hafted iron hook for dragging roots out from a safe distance. Keeps men at that distance too."), 1, 3.f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Spear},

			// ---- The barrows (dropped by the dead in barrow dungeons) ----
			{TEXT("Item_BarrowAlloy"), TEXT("Barrow Alloy"), TEXT("A shard of dark metal no living smith can name, cold even in the forge. A little of it changes the whole blade."), 10, 0.8f, {Item_Material, Item_Material_Metal, Item_Material_Catalyst}},
			{TEXT("Item_GhoulTalon"), TEXT("Ghoul Talon"), TEXT("Long as a finger and harder than horn. Ground fine and worked into a binding, it holds where glue will not."), 10, 0.1f, {Item_Material, Item_Material_Animal, Item_Material_Catalyst}},

			{TEXT("Item_RootrotCore"), TEXT("Rootrot Core"), TEXT("The knotted heart of a root that had learned to walk. It is still warm. A sliver of it in the quench does things no smith will explain."), 10, 0.5f, {Item_Material, Item_Material_Rootrot, Item_Material_Catalyst}},

			// ---- Damaged salvage (dropped by outlaws in bandit hideouts instead of whole gear) ----
			{TEXT("Item_BrokenWeapon"), TEXT("Broken Weapon"), TEXT("Snapped, notched or bent past use. There is still iron in it for a smith."), 10, 1.5f, {Item_Material, Item_Material_Metal}},
			{TEXT("Item_SplitMail"), TEXT("Split Mail"), TEXT("Rings and plates burst by whatever killed the last owner. Worth more to a forge than to a back."), 5, 6.f, {Item_Material, Item_Material_Metal}},
			{TEXT("Item_TornLeathers"), TEXT("Torn Leathers"), TEXT("Slashed, sodden and stiff with old blood. A tanner can save some of it."), 10, 2.f, {Item_Material, Item_Material_Animal}},

			// ---- Boss trophies (one per boss; always drops) ----
			{TEXT("Item_WarlordBanner"), TEXT("The Hollow Warlord's Banner"), TEXT("A ragged war-banner of a muster that ended a century ago, taken from the Hollow Warlord's camp. Any hall will pay to hang it."), 1, 4.f, {Item_Trophy}},
			{TEXT("Item_GraftHeartwood"), TEXT("Graft-Knot Heartwood"), TEXT("Root-wood from where two severed runs grew back together at a graft-stone. Iron-hard and cold in summer. The Order pays to see it burned; others pay more not to."), 5, 3.f, {Item_Trophy, Item_Material, Item_Material_Rootrot}},
			{TEXT("Item_CompanySeal"), TEXT("The Seal-Eater's Broken Seal"), TEXT("Half of a Coinsworn company seal, bitten clean through. Every hiring fair has a price posted for it."), 1, 0.2f, {Item_Trophy}},
			{TEXT("Item_PyreBell"), TEXT("Cracked Pyre-Bell"), TEXT("A hand-bell blackened by a hundred burnings. The Order of the Ashen Bell will want it back, and will not say why."), 1, 1.5f, {Item_Trophy}},
			{TEXT("Item_RootBoundTorc"), TEXT("Root-Bound Torc"), TEXT("A Barrow chieftain's silver torc, grown through with pale root. His clan will pay the blood-price to bury it."), 1, 1.f, {Item_Trophy}},
			{TEXT("Item_WightCrown"), TEXT("Crown of the Barrow-Wight"), TEXT("A plain iron ring, worn thin on the inside. No one who has held it wants to put it on. The Order wants it back under stone; collectors want it more."), 1, 1.f, {Item_Trophy}},

			// ---- Healing, Shields & Tier II Combat Gear ----
			{TEXT("Item_Bandage"), TEXT("Linen Bandage"), TEXT("Clean cloth bound over a wound. Mends flesh slowly when out of combat."), 10, 0.2f, {Item_Material}},
			{TEXT("Item_HealingPoultice"), TEXT("Herbal Poultice"), TEXT("Crushed herbs and grey sap steeped into a strong field salve."), 5, 0.4f, {Item_Material}},
			{TEXT("Item_WoodShield"), TEXT("Ashwood Roundshield"), TEXT("Light rimmed shield for parrying blows and turning arrows."), 1, 3.f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_OffHand, false, EDAWeaponKind::Unarmed, EDAArmourClass::Cloth},
			{TEXT("Item_IronShield"), TEXT("Iron-Bossed Kite Shield"), TEXT("Heavy iron-faced ward built to weather warlord strikes."), 1, 6.f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_OffHand, false, EDAWeaponKind::Unarmed, EDAArmourClass::Mail},
			{TEXT("Item_Greataxe"), TEXT("Two-Handed Greataxe"), TEXT("Long-hafted cleaving axe. Shatters guard posture on heavy swings."), 1, 7.f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Axe},
			{TEXT("Item_WarBow"), TEXT("Yew Warbow"), TEXT("Heavy draw bow firing ballistic arrows across the valley."), 1, 2.2f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Bow},
			{TEXT("Item_SteelSword"), TEXT("Tempered Bastard Sword"), TEXT("Tier II forged blade balanced for sustained duels."), 1, 3.8f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Sword},
			{TEXT("Item_SteelPlate"), TEXT("Tempered Plate Harness"), TEXT("Tier II articulated plate that turns blades and arrows alike."), 1, 20.f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_Chest, false, EDAWeaponKind::Unarmed, EDAArmourClass::Plate},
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
			{TEXT("Recipe_TanBlightedHide"), TEXT("Salt and Tan Grey-Veined Hides"), {{TEXT("Item_BlightedHide"), 3}, {TEXT("Item_Salt"), 1}}, {{TEXT("Item_Leather"), 1}}, 14.f},
			{TEXT("Recipe_SawPlanks"), TEXT("Saw Planks"), {{TEXT("Item_Log"), 1}}, {{TEXT("Item_Plank"), 2}}, 5.f},
			{TEXT("Recipe_SmeltIron"), TEXT("Smelt Iron"), {{TEXT("Item_IronOre"), 2}}, {{TEXT("Item_IronIngot"), 1}}, 8.f},
			{TEXT("Recipe_SmeltBrokenWeapons"), TEXT("Melt Down Broken Weapons"), {{TEXT("Item_BrokenWeapon"), 2}}, {{TEXT("Item_IronIngot"), 1}}, 8.f},
			{TEXT("Recipe_SmeltSplitMail"), TEXT("Melt Down Split Mail"), {{TEXT("Item_SplitMail"), 1}}, {{TEXT("Item_IronIngot"), 2}}, 12.f},
			{TEXT("Recipe_RetanLeathers"), TEXT("Retan Torn Leathers"), {{TEXT("Item_TornLeathers"), 2}}, {{TEXT("Item_Leather"), 1}}, 10.f},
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
			{TEXT("Recipe_Bandage"), TEXT("Roll Linen Bandages"), {{TEXT("Item_Herbs"), 2}}, {{TEXT("Item_Bandage"), 2}}, 3.f},
			{TEXT("Recipe_HealingPoultice"), TEXT("Steep Herbal Poultice"), {{TEXT("Item_Herbs"), 3}, {TEXT("Item_GreySap"), 1}}, {{TEXT("Item_HealingPoultice"), 1}}, 6.f},
			{TEXT("Recipe_WoodShield"), TEXT("Join Ashwood Roundshield"), {{TEXT("Item_Plank"), 3}, {TEXT("Item_IronIngot"), 1}}, {{TEXT("Item_WoodShield"), 1}}, 12.f},
			{TEXT("Recipe_IronShield"), TEXT("Forge Iron-Bossed Shield"), {{TEXT("Item_IronIngot"), 4}, {TEXT("Item_Plank"), 2}}, {{TEXT("Item_IronShield"), 1}}, 22.f},
			{TEXT("Recipe_Greataxe"), TEXT("Forge Two-Handed Greataxe"), {{TEXT("Item_IronIngot"), 5}, {TEXT("Item_Plank"), 2}}, {{TEXT("Item_Greataxe"), 1}}, 25.f},
			{TEXT("Recipe_WarBow"), TEXT("Tiller Yew Warbow"), {{TEXT("Item_Plank"), 3}, {TEXT("Item_Sinew"), 3}}, {{TEXT("Item_WarBow"), 1}}, 18.f},
			{TEXT("Recipe_SteelSword"), TEXT("Forge Tempered Bastard Sword"), {{TEXT("Item_IronIngot"), 6}, {TEXT("Item_Leather"), 2}}, {{TEXT("Item_SteelSword"), 1}}, 28.f},
			{TEXT("Recipe_SteelPlate"), TEXT("Forge Tempered Plate Harness"), {{TEXT("Item_IronIngot"), 14}, {TEXT("Item_Leather"), 3}}, {{TEXT("Item_SteelPlate"), 1}}, 55.f},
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
		else if (Id == FName(TEXT("Item_Greataxe")))
		{
			Def->Weapon.BaseDamage = 44.f;
			Def->Weapon.Reach = 175.f;
			Def->Weapon.SwingDuration = 1.1f;
			Def->Weapon.StaminaCost = 18.f;
		}
		else if (Id == FName(TEXT("Item_SteelSword")))
		{
			Def->Weapon.BaseDamage = 34.f;
		}
		else if (Id == FName(TEXT("Item_WarBow")))
		{
			Def->Weapon.BaseDamage = 36.f;
			Def->Weapon.Reach = 4500.f;
			Def->Weapon.ProjectileSpeed = 4200.f;
			Def->Weapon.AmmoItemId = FName(TEXT("Item_Arrow"));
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
