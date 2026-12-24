// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAGameplayTags.h"

namespace DAGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Data.Damage", "SetByCaller: base damage of a hit");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_PostureDamage, "Data.PostureDamage", "SetByCaller: posture damage of a hit");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Heal, "Data.Heal", "SetByCaller: healing amount");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Duration, "Data.Duration", "SetByCaller: effect duration in seconds");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Buff_MaxHealth, "Data.Buff.MaxHealth", "SetByCaller: max health a buff adds");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Buff_MaxStamina, "Data.Buff.MaxStamina", "SetByCaller: max stamina a buff adds");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Buff_StaminaRegen, "Data.Buff.StaminaRegen", "SetByCaller: stamina per second a buff adds");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Melee_Light, "Input.Melee.Light", "Light melee attack input");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Melee_Heavy, "Input.Melee.Heavy", "Heavy melee attack input");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Block, "Input.Block", "Block and parry input");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Dodge, "Input.Dodge", "Dodge input");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Heal, "Input.Heal", "Bandage or remedy healing input");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Melee_Light, "Ability.Melee.Light", "Light melee attack ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Melee_Heavy, "Ability.Melee.Heavy", "Heavy melee attack ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Block, "Ability.Block", "Block and parry ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Dodge, "Ability.Dodge", "Dodge ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Heal, "Ability.Heal", "Out-of-combat bandage/remedy heal ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "Character is dead");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Downed, "State.Downed", "Character is downed (awaiting revive or execution)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Attacking, "State.Attacking", "Character is mid-attack");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dodging, "State.Dodging", "Character is mid-dodge");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Blocking, "State.Blocking", "Character is holding block");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Parrying, "State.Parrying", "Character is inside the timed parry window");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_PostureBroken, "State.PostureBroken", "Character posture is broken and stunned");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Staggered, "State.Staggered", "Character's melee attack was parried and they are reeling from it");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_GuardBroken, "State.GuardBroken", "Character's guard gave way (out of stamina, or their shield broke) and they are reeling from it");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Lockout_Attack, "State.Lockout.Attack", "Character can't start an attack");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Lockout_Guard, "State.Lockout.Guard", "Character can't raise their guard");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Lockout_Dodge, "State.Lockout.Dodge", "Character can't dodge");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Lockout_Heal, "State.Lockout.Heal", "Character can't start bandaging");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invulnerable, "State.Invulnerable", "Incoming damage is ignored (dodge i-frames)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Healing, "State.Healing", "Character is applying a bandage or remedy over time");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Stamina_RegenBlocked, "State.Stamina.RegenBlocked", "Stamina does not regenerate while present (blocking, sprinting)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_WellFed, "State.WellFed", "A meal's buff is active");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Status_Weather_HotFood, "Status.Weather.HotFood", "A hot meal is keeping the player warm");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Ailment, "State.Ailment", "Parent of ailments a remedy can lift");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Ailment_Bleeding, "State.Ailment.Bleeding", "Losing blood");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Ailment_Burning, "State.Ailment.Burning", "On fire or badly burned");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Ailment_Poisoned, "State.Ailment.Poisoned", "Poisoned");
}
