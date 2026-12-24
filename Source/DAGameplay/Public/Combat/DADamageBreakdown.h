// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DADamageBreakdown.generated.h"

/** How one hit's damage was worked out: Base times every step below. Kept so a death can be explained afterwards. */
USTRUCT()
struct DAGAMEPLAY_API FDADamageBreakdown
{
	GENERATED_BODY()

	/** The attacker's weapon and skill, or the enemy's attack. 0 = not told (another player's strength is their own business). */
	UPROPERTY()
	float Base = 0.f;

	/** The defender's stance: below 1 behind a guard, above 1 while reeling. */
	UPROPERTY()
	float Stance = 1.f;

	/** The attack's d20, where dice are on. */
	UPROPERTY()
	float Roll = 1.f;

	UPROPERTY()
	float Critical = 1.f;

	/** The blow's damage type against the defender's armour. */
	UPROPERTY()
	float Armour = 1.f;

	/** The season's rule for players hurting players. */
	UPROPERTY()
	float Rules = 1.f;

	/** What is left after the defender's damage reduction. */
	UPROPERTY()
	float Reduction = 1.f;

	float Total() const { return Base * Stance * Roll * Critical * Armour * Rules * Reduction; }
};
