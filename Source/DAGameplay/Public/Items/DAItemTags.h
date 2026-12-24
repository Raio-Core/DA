// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/**
 * Item classification, damage types and armour classes. Kept apart from DAGameplayTags so weapons and items can grow
 * without touching the shared tag list.
 */
namespace DAItemTags
{
	// What an item is (UDAItemDefinition::ItemTags). Markets, job orders and NPC wants filter on these.
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Food);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Food_Meat);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Material);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Material_Animal);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Material_Wood);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Material_Stone);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Material_Metal);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Material_Herb);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Ammo);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Gear_Weapon);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Gear_Armour);
	/** Held in the off hand, this takes the blows a raised guard catches (see UDAEquipmentComponent::GetShieldSlot). */
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Gear_Shield);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Spoiled);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Material_Rootrot);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Material_Catalyst);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Trophy);
	// Tools: a wielded item with one of these may work the matching gathering node.
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Tool);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Tool_Woodcutting);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Tool_Mining);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Contraband);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Tool_Fishing);

	// Put on a damage spec as a dynamic asset tag; UDAExecCalc_Damage reads it.
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Slash);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Pierce);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Blunt);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Arcane);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Fire);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Cold);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Damage_Type_Rot);

	// Loose tags on the wearer's ability system, set by the server from worn gear (or an enemy's definition).
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Armour_Class_Cloth);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Armour_Class_Leather);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Armour_Class_Mail);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Armour_Class_Plate);
}
