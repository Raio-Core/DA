// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Plain rules for vitals (Health, Shield, Stamina, Mana) and their max values.
 * UDAAttributeSet applies them; the tests check them without GAS.
 */
namespace DAVitalRules
{
	/** Lowest MaxHealth can go, so taking off gear or a debuff never kills a character by itself. */
	inline constexpr float MinMaxHealth = 1.f;

	/** Lowest MaxStamina can go, so a character can always act a little. */
	inline constexpr float MinMaxStamina = 1.f;

	/** A max value after clamping to its floor (MinMaxHealth, MinMaxStamina, or 0 for Shield and Mana). */
	inline float ClampMax(float NewMax, float Floor)
	{
		return FMath::Max(NewMax, Floor);
	}

	/** Current value after its max changed: pulled down to the new max when above it, never raised. */
	inline float CurrentAfterMaxChange(float Current, float NewMax)
	{
		return FMath::Min(Current, FMath::Max(NewMax, 0.f));
	}
}
