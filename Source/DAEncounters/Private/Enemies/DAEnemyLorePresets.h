// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class UDAEnemyDefinition;

/**
 * The enemies drawn from the world pack (Docs/Lore): Rootrot-touched beasts and roots, an outlaw and a deserter for each
 * of the ten powers, the dead of the barrows, and five bosses. Private to the module; DAEnemyPresets exposes them with the starter set.
 */
namespace DAEnemyLorePresets
{
	TArray<FName> GetIds();

	bool IsBoss(FName Id);

	/** Fills Def for a lore preset ID. False (and Def untouched) if the ID is not one of them. */
	bool Build(UDAEnemyDefinition& Def, FName Id);
}
