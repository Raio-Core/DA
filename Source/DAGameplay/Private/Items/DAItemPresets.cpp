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
		/** The skill and level a player needs to start it. Null = anyone. */
		const TCHAR* RequiredSkill = nullptr;
		int32 RequiredSkillLevel = 0;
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
			{TEXT("Item_LoadedDice"), TEXT("Loaded Dice"), TEXT("Bone dice weighted on one side. They tilt the prison tables a little your way."), 1, 0.05f, {Item_Contraband}},
			{TEXT("Item_BonePick"), TEXT("Bone Pick"), TEXT("A sliver of bone filed thin enough to work a cell lock."), 1, 0.05f, {Item_Contraband}},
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

			// ---- Fish (see DALivelihoods/Fishing) ----
			{TEXT("Item_RawFish"), TEXT("Fresh Fish"), TEXT("Gutted on the bank. Cook or smoke it today."), 20, 0.4f, {Item_Food, Item_Food_Meat}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 18.f, TEXT("Item_SpoiledMeat")},
			{TEXT("Item_RoastFish"), TEXT("Roast Fish"), TEXT("Crisp skin and a smell that fills the street."), 20, 0.3f, {Item_Food, Item_Food_Meat}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 48.f, TEXT("Item_SpoiledMeat")},
			{TEXT("Item_SmokedFish"), TEXT("Smoked Fish"), TEXT("Hung a day over oak. Keeps through a winter."), 20, 0.3f, {Item_Food, Item_Food_Meat}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 24.f * 60.f, TEXT("Item_SpoiledMeat")},
			{TEXT("Item_SilverEel"), TEXT("Silver Eel"), TEXT("A rent-eel, fat for its journey to the sea. Some lords still take their dues in these."), 10, 0.8f, {Item_Trophy}},
			{TEXT("Item_OldPike"), TEXT("Old Pike"), TEXT("Long as an arm, with three broken hooks in its jaw. An alewife will hang it over the door."), 5, 4.f, {Item_Trophy}},
			{TEXT("Item_KingSalmon"), TEXT("King Salmon"), TEXT("By old law it belongs to the lord of the river. By older custom, to whoever is out of sight."), 5, 5.f, {Item_Trophy}},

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
			{TEXT("Item_Shiv"), TEXT("Bone Shiv"), TEXT("A bone ground to a point in a prison workshop. Contraband anywhere honest."), 1, 0.3f, {Item_Gear_Weapon, Item_Contraband}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Dagger},
			{TEXT("Item_Sword"), TEXT("Arming Sword"), TEXT("The all-rounder. Struggles against mail and plate."), 1, 3.f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Sword},
			{TEXT("Item_Axe"), TEXT("Bearded Axe"), TEXT("Slow, heavy blows. Fells trees as well as men."), 1, 4.f, {Item_Gear_Weapon, Item_Tool_Woodcutting}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Axe},
			{TEXT("Item_Spear"), TEXT("Boar Spear"), TEXT("Long reach; finds the gaps in leather and mail."), 1, 3.5f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Spear},
			{TEXT("Item_Bow"), TEXT("Hunting Bow"), TEXT("Shoots arrows from your pack. The hunter's weapon."), 1, 1.5f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Bow},
			{TEXT("Item_Pickaxe"), TEXT("Pickaxe"), TEXT("For rock and ore. A poor weapon, but a weapon."), 1, 4.f, {Item_Gear_Weapon, Item_Tool_Mining}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Axe},
			{TEXT("Item_FishingRod"), TEXT("Fishing Rod"), TEXT("Ash and sinew, with a bone hook. Hold it by the water and be patient."), 1, 1.f, {Item_Gear_Weapon, Item_Tool_Fishing}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Staff},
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
			{TEXT("Item_WoodShield"), TEXT("Ashwood Roundshield"), TEXT("Light rimmed shield for parrying blows and turning arrows."), 1, 3.f, {Item_Gear_Armour, Item_Gear_Shield}, DAEquipmentTags::Equip_Slot_OffHand, false, EDAWeaponKind::Unarmed, EDAArmourClass::Cloth},
			{TEXT("Item_IronShield"), TEXT("Iron-Bossed Kite Shield"), TEXT("Heavy iron-faced ward built to weather warlord strikes."), 1, 6.f, {Item_Gear_Armour, Item_Gear_Shield}, DAEquipmentTags::Equip_Slot_OffHand, false, EDAWeaponKind::Unarmed, EDAArmourClass::Mail},
			{TEXT("Item_Greataxe"), TEXT("Two-Handed Greataxe"), TEXT("Long-hafted cleaving axe. Shatters guard posture on heavy swings."), 1, 7.f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Axe},
			{TEXT("Item_WarBow"), TEXT("Yew Warbow"), TEXT("Heavy draw bow firing ballistic arrows across the valley."), 1, 2.2f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Bow},
			{TEXT("Item_SteelSword"), TEXT("Tempered Bastard Sword"), TEXT("Tier II forged blade balanced for sustained duels."), 1, 3.8f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Sword},
			{TEXT("Item_SteelPlate"), TEXT("Tempered Plate Harness"), TEXT("Tier II articulated plate that turns blades and arrows alike."), 1, 20.f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_Chest, false, EDAWeaponKind::Unarmed, EDAArmourClass::Plate},

			// ---- Seasoned and master materials: gathered or worked only by practised hands (see Docs/TDD/14-Skills.md) ----
			{TEXT("Item_BlackOakLog"), TEXT("Black Oak Log"), TEXT("Slow-grown and near black at the heart. It turns a poor axe and a poor woodcutter alike."), 20, 5.0f, {Item_Material, Item_Material_Wood}},
			{TEXT("Item_BlackOakPlank"), TEXT("Black Oak Plank"), TEXT("Dense, straight and hard as horn. Shields made of it outlive their bearers."), 40, 2.0f, {Item_Material, Item_Material_Wood}},
			{TEXT("Item_BarrowYewLog"), TEXT("Barrow Yew Log"), TEXT("Wood from a yew older than the mound it stands on. Red heart, pale rim, and not a straight inch in it."), 10, 5.0f, {Item_Material, Item_Material_Wood}},
			{TEXT("Item_YewStave"), TEXT("Yew Stave"), TEXT("Heart and sapwood split along one unbroken grain. One log in a master's hands gives two."), 20, 1.2f, {Item_Material, Item_Material_Wood}},
			{TEXT("Item_DeepOre"), TEXT("Deep Iron Ore"), TEXT("Heavy black ore from seams the old pits stopped short of."), 20, 3.5f, {Item_Material, Item_Material_Metal}},
			{TEXT("Item_FineSteelIngot"), TEXT("Fine Steel Ingot"), TEXT("Folded, slagged and folded again until it rings."), 20, 2.0f, {Item_Material, Item_Material_Metal}},
			{TEXT("Item_PaleOre"), TEXT("Pale Ore"), TEXT("Grey-white and cold in the hand. The Highdelve Folk will not say what they call it, nor sell it."), 20, 3.0f, {Item_Material, Item_Material_Metal}},
			{TEXT("Item_PaleIngot"), TEXT("Pale Ingot"), TEXT("The metal the delvers set in the sills of their dead mines. Light, bright, and slow to take a mark."), 20, 1.5f, {Item_Material, Item_Material_Metal}},
			{TEXT("Item_Moonwort"), TEXT("Moonwort"), TEXT("A small fern that hides in open grass. Those who know it say it is easier to find at dusk."), 30, 0.1f, {Item_Material, Item_Material_Herb}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 96.f, nullptr},
			{TEXT("Item_Mandrake"), TEXT("Mandrake Root"), TEXT("Forked, bitter and dangerous. Dug wrong, it is a dead root; dug right, it is worth the walk."), 20, 0.3f, {Item_Material, Item_Material_Herb}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 24.f * 14.f, nullptr},
			{TEXT("Item_OakTannedLeather"), TEXT("Oak-Tanned Leather"), TEXT("A year's tanning done in a master's hurry: thick, brown and slow to cut."), 20, 1.5f, {Item_Material, Item_Material_Animal}},
			{TEXT("Item_BoiledLeather"), TEXT("Boiled Leather Plate"), TEXT("Oak-tanned leather shaped wet, boiled in wax and dried over a form. Knocks like wood."), 20, 1.5f, {Item_Material, Item_Material_Animal}},

			// ---- Seasoned and master goods ----
			{TEXT("Item_RaisedPie"), TEXT("Raised Game Pie"), TEXT("Game and herbs under a crust thick enough to travel. Keeps a week."), 10, 0.6f, {Item_Food, Item_Food_Meat}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 24.f * 7.f, nullptr},
			{TEXT("Item_FeastPlatter"), TEXT("Feast Platter"), TEXT("One guest's share of a table that took all day: roast, bread, eggs and green sauce."), 10, 0.8f, {Item_Food, Item_Food_Meat}, {}, false, EDAWeaponKind::Unarmed, EDAArmourClass::None, 72.f, nullptr},
			{TEXT("Item_MoonwortSalve"), TEXT("Moonwort Salve"), TEXT("A green salve that draws a wound closed. Healers trade it by the thumbnail."), 10, 0.2f, {Item_Material}},
			{TEXT("Item_MandrakeDraught"), TEXT("Mandrake Draught"), TEXT("A measured sleep in a stoppered horn. Measure it wrong and it is a longer one."), 5, 0.4f, {Item_Material}},
			{TEXT("Item_FineSteelSword"), TEXT("Fine Steel Sword"), TEXT("A smith's proof of trade. Holds its edge through a long day."), 1, 3.4f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Sword},
			{TEXT("Item_BlackOakSpear"), TEXT("Black Oak Spear"), TEXT("A fine steel head on a black oak shaft. Heavy in the hand, sure at the point."), 1, 3.6f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Spear},
			{TEXT("Item_PaleSword"), TEXT("Pale Sword"), TEXT("Lighter than it looks and brighter than it should be. Few smiths have made a second."), 1, 2.6f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Sword},
			{TEXT("Item_MasterLongbow"), TEXT("Barrow Yew Longbow"), TEXT("Two staves' worth of failure for every bow that holds. This one holds."), 1, 1.8f, {Item_Gear_Weapon}, DAEquipmentTags::Equip_Slot_MainHand, true, EDAWeaponKind::Bow},
			{TEXT("Item_BlackOakShield"), TEXT("Black Oak Shield"), TEXT("Broad, dark and rimmed in fine steel. Axes stick in it and stay there."), 1, 4.0f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_OffHand, false, EDAWeaponKind::Unarmed, EDAArmourClass::Cloth},
			{TEXT("Item_OakTannedCoat"), TEXT("Oak-Tanned Coat"), TEXT("A long coat of thick leather, laced close and lighter than it looks."), 1, 4.5f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_Chest, false, EDAWeaponKind::Unarmed, EDAArmourClass::Leather},
			{TEXT("Item_BoiledHarness"), TEXT("Boiled Leather Harness"), TEXT("Shaped plates of boiled leather over a soft coat. Moves without a sound."), 1, 4.0f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_Chest, false, EDAWeaponKind::Unarmed, EDAArmourClass::Leather},
			{TEXT("Item_PalePlate"), TEXT("Pale Harness"), TEXT("Full plate of the delvers' metal at little more than the weight of mail."), 1, 13.0f, {Item_Gear_Armour}, DAEquipmentTags::Equip_Slot_Chest, false, EDAWeaponKind::Unarmed, EDAArmourClass::Plate},
			// ---- Information (survey maps; contents kept by UDAInformationSubsystem, not in the stack) ----
			{TEXT("Item_SurveySheet"), TEXT("Blank Survey Sheet"), TEXT("Scraped leather, ruled and inked at the edges. Take it to a cairn or watchtower to map the land around."), 10, 0.1f, {Item_Material}},
			{TEXT("Item_SurveyMap"), TEXT("Survey Map"), TEXT("Veins, fords and worse, as they were the day it was drawn. The older it gets, the less it can be trusted."), 1, 0.1f, {}},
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
			{TEXT("Recipe_FishingRod"), TEXT("Make Fishing Rod"), {{TEXT("Item_Plank"), 1}, {TEXT("Item_Sinew"), 2}, {TEXT("Item_Bone"), 1}}, {{TEXT("Item_FishingRod"), 1}}, 8.f},
			{TEXT("Recipe_RoastFish"), TEXT("Roast Fish"), {{TEXT("Item_RawFish"), 1}}, {{TEXT("Item_RoastFish"), 1}}, 4.f},
			{TEXT("Recipe_SmokeFish"), TEXT("Smoke Fish"), {{TEXT("Item_RawFish"), 3}, {TEXT("Item_Log"), 1}}, {{TEXT("Item_SmokedFish"), 3}}, 8.f},
			{TEXT("Recipe_Spear"), TEXT("Make Boar Spear"), {{TEXT("Item_IronIngot"), 1}, {TEXT("Item_Plank"), 2}}, {{TEXT("Item_Spear"), 1}}, 12.f},
			{TEXT("Recipe_Bow"), TEXT("Make Hunting Bow"), {{TEXT("Item_Plank"), 2}, {TEXT("Item_Sinew"), 2}}, {{TEXT("Item_Bow"), 1}}, 12.f},
			{TEXT("Recipe_Staff"), TEXT("Make Quarterstaff"), {{TEXT("Item_Plank"), 2}, {TEXT("Item_Antler"), 1}}, {{TEXT("Item_Staff"), 1}}, 8.f},
			{TEXT("Recipe_LeatherJerkin"), TEXT("Stitch Leather Jerkin"), {{TEXT("Item_Leather"), 4}, {TEXT("Item_Sinew"), 2}}, {{TEXT("Item_LeatherJerkin"), 1}}, 15.f},
			{TEXT("Recipe_MailShirt"), TEXT("Link Mail Shirt"), {{TEXT("Item_IronIngot"), 6}, {TEXT("Item_Leather"), 1}}, {{TEXT("Item_MailShirt"), 1}}, 30.f},
			{TEXT("Recipe_PlateCuirass"), TEXT("Forge Plate Cuirass"), {{TEXT("Item_IronIngot"), 10}, {TEXT("Item_Leather"), 2}}, {{TEXT("Item_PlateCuirass"), 1}}, 45.f},
			{TEXT("Recipe_Bandage"), TEXT("Roll Linen Bandages"), {{TEXT("Item_Herbs"), 2}}, {{TEXT("Item_Bandage"), 2}}, 3.f},
			{TEXT("Recipe_PrisonShiv"), TEXT("Grind a Bone Shiv"), {{TEXT("Item_Bone"), 1}}, {{TEXT("Item_Shiv"), 1}}, 8.f},
			{TEXT("Recipe_LoadedDice"), TEXT("Carve Loaded Dice"), {{TEXT("Item_Bone"), 1}}, {{TEXT("Item_LoadedDice"), 1}}, 6.f},
			{TEXT("Recipe_BonePick"), TEXT("File a Bone Pick"), {{TEXT("Item_Bone"), 1}}, {{TEXT("Item_BonePick"), 1}}, 5.f},
			{TEXT("Recipe_HealingPoultice"), TEXT("Steep Herbal Poultice"), {{TEXT("Item_Herbs"), 3}, {TEXT("Item_GreySap"), 1}}, {{TEXT("Item_HealingPoultice"), 1}}, 6.f},
			{TEXT("Recipe_WoodShield"), TEXT("Join Ashwood Roundshield"), {{TEXT("Item_Plank"), 3}, {TEXT("Item_IronIngot"), 1}}, {{TEXT("Item_WoodShield"), 1}}, 12.f},
			{TEXT("Recipe_IronShield"), TEXT("Forge Iron-Bossed Shield"), {{TEXT("Item_IronIngot"), 4}, {TEXT("Item_Plank"), 2}}, {{TEXT("Item_IronShield"), 1}}, 22.f},
			{TEXT("Recipe_Greataxe"), TEXT("Forge Two-Handed Greataxe"), {{TEXT("Item_IronIngot"), 5}, {TEXT("Item_Plank"), 2}}, {{TEXT("Item_Greataxe"), 1}}, 25.f},
			{TEXT("Recipe_WarBow"), TEXT("Tiller Yew Warbow"), {{TEXT("Item_Plank"), 3}, {TEXT("Item_Sinew"), 3}}, {{TEXT("Item_WarBow"), 1}}, 18.f},
			{TEXT("Recipe_SteelSword"), TEXT("Forge Tempered Bastard Sword"), {{TEXT("Item_IronIngot"), 6}, {TEXT("Item_Leather"), 2}}, {{TEXT("Item_SteelSword"), 1}}, 28.f},
			{TEXT("Recipe_SteelPlate"), TEXT("Forge Tempered Plate Harness"), {{TEXT("Item_IronIngot"), 14}, {TEXT("Item_Leather"), 3}}, {{TEXT("Item_SteelPlate"), 1}}, 55.f},

			// ---- Seasoned and master recipes. Craft seconds x ChallengePerCraftSecond (2) is how hard each one is, so about
			// 25 to 35 s carries a skill to the eighties and 50 s or more carries it past 100. ----
			{TEXT("Recipe_BlackOakPlanks"), TEXT("Saw Black Oak"), {{TEXT("Item_BlackOakLog"), 1}}, {{TEXT("Item_BlackOakPlank"), 2}}, 26.f, TEXT("Skill_Woodworking"), 30},
			{TEXT("Recipe_BlackOakShield"), TEXT("Join Black Oak Shield"), {{TEXT("Item_BlackOakPlank"), 4}, {TEXT("Item_FineSteelIngot"), 1}}, {{TEXT("Item_BlackOakShield"), 1}}, 32.f, TEXT("Skill_Woodworking"), 45},
			{TEXT("Recipe_BlackOakSpear"), TEXT("Make Black Oak Spear"), {{TEXT("Item_BlackOakPlank"), 2}, {TEXT("Item_FineSteelIngot"), 1}, {TEXT("Item_Sinew"), 2}}, {{TEXT("Item_BlackOakSpear"), 1}}, 34.f, TEXT("Skill_Woodworking"), 50},
			{TEXT("Recipe_YewStaves"), TEXT("Split Yew Staves"), {{TEXT("Item_BarrowYewLog"), 1}}, {{TEXT("Item_YewStave"), 2}}, 50.f, TEXT("Skill_Woodworking"), 70},
			{TEXT("Recipe_MasterLongbow"), TEXT("Tiller Barrow Yew Longbow"), {{TEXT("Item_YewStave"), 3}, {TEXT("Item_Sinew"), 4}, {TEXT("Item_Antler"), 1}}, {{TEXT("Item_MasterLongbow"), 1}}, 55.f, TEXT("Skill_Woodworking"), 80},
			{TEXT("Recipe_FineSteel"), TEXT("Fold Fine Steel"), {{TEXT("Item_DeepOre"), 3}, {TEXT("Item_IronIngot"), 1}}, {{TEXT("Item_FineSteelIngot"), 1}}, 28.f, TEXT("Skill_Smithing"), 45},
			{TEXT("Recipe_FineSteelSword"), TEXT("Forge Fine Steel Sword"), {{TEXT("Item_FineSteelIngot"), 4}, {TEXT("Item_OakTannedLeather"), 1}}, {{TEXT("Item_FineSteelSword"), 1}}, 36.f, TEXT("Skill_Smithing"), 50},
			{TEXT("Recipe_PaleIngot"), TEXT("Smelt Pale Ore"), {{TEXT("Item_PaleOre"), 3}, {TEXT("Item_FineSteelIngot"), 1}}, {{TEXT("Item_PaleIngot"), 1}}, 50.f, TEXT("Skill_Smithing"), 75},
			{TEXT("Recipe_PaleSword"), TEXT("Forge Pale Sword"), {{TEXT("Item_PaleIngot"), 4}, {TEXT("Item_BoiledLeather"), 1}}, {{TEXT("Item_PaleSword"), 1}}, 55.f, TEXT("Skill_Smithing"), 80},
			{TEXT("Recipe_PalePlate"), TEXT("Forge Pale Harness"), {{TEXT("Item_PaleIngot"), 10}, {TEXT("Item_BoiledLeather"), 3}}, {{TEXT("Item_PalePlate"), 1}}, 65.f, TEXT("Skill_Smithing"), 90},
			{TEXT("Recipe_OakTanHide"), TEXT("Oak-Tan Hides"), {{TEXT("Item_Hide"), 3}, {TEXT("Item_BlackOakLog"), 1}, {TEXT("Item_Salt"), 1}}, {{TEXT("Item_OakTannedLeather"), 1}}, 28.f, TEXT("Skill_Leatherworking"), 35},
			{TEXT("Recipe_OakTannedCoat"), TEXT("Stitch Oak-Tanned Coat"), {{TEXT("Item_OakTannedLeather"), 5}, {TEXT("Item_Sinew"), 4}}, {{TEXT("Item_OakTannedCoat"), 1}}, 34.f, TEXT("Skill_Leatherworking"), 45},
			{TEXT("Recipe_BoilLeather"), TEXT("Boil and Shape Leather"), {{TEXT("Item_OakTannedLeather"), 2}, {TEXT("Item_Bone"), 2}}, {{TEXT("Item_BoiledLeather"), 1}}, 50.f, TEXT("Skill_Leatherworking"), 70},
			{TEXT("Recipe_BoiledHarness"), TEXT("Build Boiled Leather Harness"), {{TEXT("Item_BoiledLeather"), 5}, {TEXT("Item_OakTannedLeather"), 2}, {TEXT("Item_Sinew"), 6}}, {{TEXT("Item_BoiledHarness"), 1}}, 55.f, TEXT("Skill_Leatherworking"), 80},
			{TEXT("Recipe_RaisedPie"), TEXT("Bake Raised Game Pies"), {{TEXT("Item_RawMeat"), 3}, {TEXT("Item_Grain"), 4}, {TEXT("Item_Herbs"), 2}}, {{TEXT("Item_RaisedPie"), 3}}, 22.f, TEXT("Skill_Cooking"), 20},
			{TEXT("Recipe_MoonwortSalve"), TEXT("Render Moonwort Salve"), {{TEXT("Item_Moonwort"), 3}, {TEXT("Item_Herbs"), 2}}, {{TEXT("Item_MoonwortSalve"), 2}}, 26.f, TEXT("Skill_Cooking"), 25},
			{TEXT("Recipe_FeastPlatter"), TEXT("Dress a Feast"), {{TEXT("Item_RawMeat"), 6}, {TEXT("Item_Bread"), 4}, {TEXT("Item_Egg"), 4}, {TEXT("Item_Moonwort"), 2}, {TEXT("Item_Salt"), 2}}, {{TEXT("Item_FeastPlatter"), 8}}, 50.f, TEXT("Skill_Cooking"), 60},
			{TEXT("Recipe_MandrakeDraught"), TEXT("Measure Mandrake Draught"), {{TEXT("Item_Mandrake"), 2}, {TEXT("Item_Moonwort"), 2}, {TEXT("Item_GreySap"), 1}}, {{TEXT("Item_MandrakeDraught"), 1}}, 52.f, TEXT("Skill_Cooking"), 65},
			{TEXT("Recipe_SurveySheet"), TEXT("Rule Survey Sheets"), {{TEXT("Item_Leather"), 1}, {TEXT("Item_Herbs"), 1}}, {{TEXT("Item_SurveySheet"), 2}}, 6.f},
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
			FDADamageRules::SetWeaponTypes(Def->Weapon, FDADamageTypeSettings::Get(), EDADamageType::Pierce);
			Def->Weapon.BaseDamage = 20.f;
		}
		else if (Id == FName(TEXT("Item_FishingRod")))
		{
			Def->Weapon.BaseDamage = 5.f;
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
		else if (Id == FName(TEXT("Item_FineSteelSword")))
		{
			Def->Weapon.BaseDamage = 36.f;
		}
		else if (Id == FName(TEXT("Item_PaleSword")))
		{
			// Master gear is a small step up in damage; what it really gives is lighter swings and less to carry.
			Def->Weapon.BaseDamage = 38.f;
			Def->Weapon.StaminaCost = 9.f;
		}
		else if (Id == FName(TEXT("Item_BlackOakSpear")))
		{
			Def->Weapon.BaseDamage = 34.f;
		}
		else if (Id == FName(TEXT("Item_MasterLongbow")))
		{
			Def->Weapon.BaseDamage = 40.f;
			Def->Weapon.Reach = 5000.f;
			Def->Weapon.ProjectileSpeed = 4600.f;
			Def->Weapon.AmmoItemId = FName(TEXT("Item_Arrow"));
		}
		else if (Id == FName(TEXT("Item_WarBow")))
		{
			Def->Weapon.BaseDamage = 36.f;
			Def->Weapon.Reach = 4500.f;
			Def->Weapon.ProjectileSpeed = 4200.f;
			Def->Weapon.AmmoItemId = FName(TEXT("Item_Arrow"));
		}
	}
	Def->Consumable = FDAConsumables::MakePreset(Id, Def->ItemTags, Def->Weight);
	Def->ArmourClass = Spec->Armour;
	if (Id == FName(TEXT("Item_IronShield")))
	{
		Def->MaxDurability = 180; // Outlasts the wooden one, which has the default 100.
	}
	Def->SpoilsAfterWorldHours = Spec->SpoilHours;
	Def->SpoilsInto = Spec->SpoilsInto ? FName(Spec->SpoilsInto) : NAME_None;
	if (Id == FName(TEXT("Item_SteelPlate")))
	{
		// Tempered: turns blades and arrows better than its class.
		Def->Resistances.Slash = 5.f;
		Def->Resistances.Pierce = 8.f;
	}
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
	Def->RequiredSkill = Spec->RequiredSkill ? FName(Spec->RequiredSkill) : NAME_None;
	Def->RequiredSkillLevel = Spec->RequiredSkillLevel;
	return Def;
}
