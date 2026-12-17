// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAGameplayTags.h"

namespace DAGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Data.Damage", "SetByCaller: base damage of a hit");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Melee_Light, "Input.Melee.Light", "Light melee attack input");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Dodge, "Input.Dodge", "Dodge input");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Melee_Light, "Ability.Melee.Light", "Light melee attack ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Dodge, "Ability.Dodge", "Dodge ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "Character is dead");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Attacking, "State.Attacking", "Character is mid-attack");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dodging, "State.Dodging", "Character is mid-dodge");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invulnerable, "State.Invulnerable", "Incoming damage is ignored (dodge i-frames)");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Stamina_RegenBlocked, "State.Stamina.RegenBlocked", "Stamina does not regenerate while present (blocking, sprinting)");
}
