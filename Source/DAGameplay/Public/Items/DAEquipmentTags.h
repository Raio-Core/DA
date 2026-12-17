// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/**
 * Gear slot types. An item's EquipSlot is one of these; an equipment layout slot accepts one or more.
 * Parent tags match their children, so a layout slot that accepts "Equip.Slot" takes any gear.
 * Kept apart from DAGameplayTags so equipment can change without touching the shared tag list.
 */
namespace DAEquipmentTags
{
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Equip_Slot);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Equip_Slot_Head);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Equip_Slot_Chest);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Equip_Slot_Hands);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Equip_Slot_Legs);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Equip_Slot_Feet);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Equip_Slot_MainHand);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Equip_Slot_OffHand);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Equip_Slot_Neck);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Equip_Slot_Ring);
}
