// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Items/DAItemTags.h"

namespace DAItemTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Food, "Item.Food", "Something people eat");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Food_Meat, "Item.Food.Meat", "Meat, raw or prepared");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Material, "Item.Material", "Crafting material");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Material_Animal, "Item.Material.Animal", "Hides, bone, sinew, antler");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Material_Wood, "Item.Material.Wood", "Logs and planks");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Material_Stone, "Item.Material.Stone", "Stone and salt");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Material_Metal, "Item.Material.Metal", "Ore and ingots");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Material_Herb, "Item.Material.Herb", "Gathered plants");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Ammo, "Item.Ammo", "Used up by ranged weapons");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Gear_Weapon, "Item.Gear.Weapon", "Wielded weapon");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Gear_Armour, "Item.Gear.Armour", "Worn armour");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Gear_Shield, "Item.Gear.Shield", "Shield: catches blows for a raised guard and wears down doing it");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Spoiled, "Item.Spoiled", "Gone bad; worth little");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Material_Rootrot, "Item.Material.Rootrot", "Root, sap and blighted goods from the Rootrot; burned, sold to the Order, or worse");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Material_Catalyst, "Item.Material.Catalyst", "Rare part of a monster or relic that crafters temper gear with");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Trophy, "Item.Trophy", "Proof of a notable kill; one per boss, for halls, bounties and boasting");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Tool, "Item.Tool", "Parent of tool kinds");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Tool_Woodcutting, "Item.Tool.Woodcutting", "Fells trees");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Tool_Mining, "Item.Tool.Mining", "Breaks rock and ore");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Contraband, "Item.Contraband", "Made or smuggled in prison; guards take it if they find it");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Tool_Fishing, "Item.Tool.Fishing", "Catches fish");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Type, "Damage.Type", "Parent of damage types");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Type_Slash, "Damage.Type.Slash", "Edged weapons");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Type_Pierce, "Damage.Type.Pierce", "Points and arrows");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Type_Blunt, "Damage.Type.Blunt", "Staves, clubs, hooves");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Type_Arcane, "Damage.Type.Arcane", "Workings; ignores armour");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Type_Fire, "Damage.Type.Fire", "Torches, pyres, pitch");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Type_Cold, "Damage.Type.Cold", "Winter and the barrow dead");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Damage_Type_Rot, "Damage.Type.Rot", "The Rootrot and other necrotic harm");

	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Armour_Class_Cloth, "Armour.Class.Cloth", "Heaviest worn armour is cloth");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Armour_Class_Leather, "Armour.Class.Leather", "Heaviest worn armour is leather or hide");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Armour_Class_Mail, "Armour.Class.Mail", "Heaviest worn armour is mail");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Armour_Class_Plate, "Armour.Class.Plate", "Heaviest worn armour is plate");
}
