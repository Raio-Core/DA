// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class AActor;
class ADAEnemyCharacter;
class UClass;
class UDAEnemyDefinition;
class UWorld;

/** The one way a spawner puts an enemy in the world from its ID. Server only. */
struct DAENCOUNTERS_API FDAEnemySpawning
{
	/** The definition for an ID (asset or code preset), or null with an error in the log if it is unknown or not valid. */
	static const UDAEnemyDefinition* FindUsable(FName EnemyId);

	/** The actor class it is played by: its own ActorClass, or else the plain boss or enemy class. */
	static UClass* ClassFor(const UDAEnemyDefinition& Definition);

	/**
	 * Stands an enemy on Floor. Setup runs before it begins play, for listeners and overrides. The caller must keep
	 * Definition alive for as long as the enemy lives. Null if the world refuses the spawn.
	 */
	static ADAEnemyCharacter* Spawn(UWorld& World, const UDAEnemyDefinition& Definition, const FVector& Floor, float YawDegrees, FName Region,
		uint64 Seed, AActor* Owner, TFunctionRef<void(ADAEnemyCharacter&)> Setup);
};
