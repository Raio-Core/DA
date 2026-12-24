// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class UDAEnemyDefinition;

/**
 * The damage types of the code presets' attacks, by attack name, applied after a preset is built. Kept in one table so
 * tuning them does not touch every preset. A DAEnemy asset sets its own on each attack instead.
 */
namespace DAEnemyDamageTypes
{
	/** True if the table knows an attack of this name. */
	bool Knows(FName AttackName);

	/**
	 * Sets the types on a freshly built preset. Attacks the table doesn't know keep the definition's (bludgeoning).
	 * Anything touched by the Rootrot fouls the wounds it makes: rot becomes the minor type of its other attacks.
	 */
	void Apply(UDAEnemyDefinition& Def);
}
