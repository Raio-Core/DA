// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAGameplayTags.h"

namespace DAGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Damage, "Data.Damage", "SetByCaller: base damage of a hit");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Input_Melee_Light, "Input.Melee.Light", "Light melee attack input");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Ability_Melee_Light, "Ability.Melee.Light", "Light melee attack ability");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "Character is dead");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Attacking, "State.Attacking", "Character is mid-attack");
}
