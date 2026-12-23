// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Weather/DAWeatherEffectsTags.h"

namespace DAWeatherEffectsTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Trait_Warm, "Item.Trait.Warm", "Worn item keeps the wearer warm in cold weather");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Trait_Waterproof, "Item.Trait.Waterproof", "Worn item keeps rain off");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Item_Trait_Preserved, "Item.Trait.Preserved", "Salted, smoked or dried food: heat does not speed its spoiling");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Weather_StaminaRegen, "Data.Weather.StaminaRegen", "SetByCaller: stamina regen multiplier from cold and wet");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Weather_MaxStamina, "Data.Weather.MaxStamina", "SetByCaller: max stamina multiplier from cold");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Data_Weather_MoveSpeed, "Data.Weather.MoveSpeed", "SetByCaller: move speed multiplier from snow");
}
