// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/** Native gameplay tags. Every gameplay state, input and data key is a tag. */
namespace DAGameplayTags
{
	// SetByCaller keys
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Damage);

	// Ability input (bound to Enhanced Input actions on the client)
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Melee_Light);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Input_Dodge);

	// Ability identity
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Melee_Light);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Ability_Dodge);

	// States
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Attacking);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dodging);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);
	DAGAMEPLAY_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Stamina_RegenBlocked);
}
