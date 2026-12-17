// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * Stamina rules as plain functions, so the server regen timer, the future NPC simulation and the
 * automation tests all use the same math without needing an actor or a world.
 */
namespace DAStaminaRules
{
	/**
	 * Stamina after DeltaSeconds of regen.
	 * Regen only counts the part of DeltaSeconds that falls after the post-spend delay, so a delay
	 * that ends mid-tick yields a partial tick. Never exceeds Max, never lowers Current.
	 *
	 * @param SecondsSinceSpend Time since stamina was last spent, measured at the end of this tick.
	 */
	DAGAMEPLAY_API float ComputeRegen(float Current, float Max, float RatePerSecond, float RegenDelay,
		float SecondsSinceSpend, float DeltaSeconds);

	/** True if a cost of Cost can be paid from Current. Matches GAS CheckCost (Current - Cost >= 0). */
	DAGAMEPLAY_API bool CanAfford(float Current, float Cost);
}
