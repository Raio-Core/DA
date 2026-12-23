// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class UDAEnemyDefinition;

/**
 * How hard the code presets are to stagger and which of their attacks hit like a heavy blow, applied after a preset is
 * built. Kept in one table so posture tuning does not touch every preset. A DAEnemy asset sets its own values instead.
 */
namespace DAEnemyCombatWeight
{
	/** Attacks with these names wear a guard down like a player's heavy attack: slams, charges, whirls, overheads. */
	const TArray<FName>& GetHeavyAttackNames();

	/** MaxPosture for a preset ID, or a negative value to keep the definition's default. */
	float GetPresetPosture(FName Id);

	/** Sets MaxPosture and bHeavy on a freshly built preset. */
	void Apply(UDAEnemyDefinition& Def, FName Id);
}
