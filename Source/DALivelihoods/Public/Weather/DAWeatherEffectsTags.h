// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "NativeGameplayTags.h"

/** Native tags for weather effects. */
namespace DAWeatherEffectsTags
{
	/** Worn item keeps the wearer warm (see FDAExposureRules::Clothing). */
	DALIVELIHOODS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Trait_Warm);
	/** Worn item keeps rain off. */
	DALIVELIHOODS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Trait_Waterproof);
	/** Food is salted, smoked or dried: heat does not make it spoil faster. */
	DALIVELIHOODS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Item_Trait_Preserved);
	/** SetByCaller keys of UDAGE_WeatherExposure. Each is a multiplier, 1 = no change. */
	DALIVELIHOODS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Weather_StaminaRegen);
	DALIVELIHOODS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Weather_MaxStamina);
	DALIVELIHOODS_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Data_Weather_MoveSpeed);
}
