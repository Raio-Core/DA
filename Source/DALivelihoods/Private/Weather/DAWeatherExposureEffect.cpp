// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Weather/DAWeatherExposureEffect.h"
#include "DAAttributeSet.h"
#include "Weather/DAWeatherEffectsTags.h"

UDAGE_WeatherExposure::UDAGE_WeatherExposure()
{
	DurationPolicy = EGameplayEffectDurationType::Infinite;

	const auto Multiply = [this](const FGameplayAttribute& Attribute, const FGameplayTag& Tag)
	{
		FSetByCallerFloat Caller;
		Caller.DataTag = Tag;
		FGameplayModifierInfo Info;
		Info.Attribute = Attribute;
		Info.ModifierOp = EGameplayModOp::Multiplicitive;
		Info.ModifierMagnitude = FGameplayEffectModifierMagnitude(Caller);
		Modifiers.Add(Info);
	};
	Multiply(UDAAttributeSet::GetStaminaRegenRateAttribute(), DAWeatherEffectsTags::Data_Weather_StaminaRegen);
	Multiply(UDAAttributeSet::GetMaxStaminaAttribute(), DAWeatherEffectsTags::Data_Weather_MaxStamina);
	Multiply(UDAAttributeSet::GetMoveSpeedScaleAttribute(), DAWeatherEffectsTags::Data_Weather_MoveSpeed);
}
