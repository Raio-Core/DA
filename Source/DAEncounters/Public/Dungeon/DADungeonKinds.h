// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeon.h"
#include "Dungeon/DADungeonGate.h"
#include "DADungeonKinds.generated.h"

/**
 * An outlaw camp behind a palisade, open to the sky: yards with firepits, tent yards, and a last yard with a lookout tower and
 * the captain. Everything a DADungeon can be set to can be changed here too, Auto Layout off for a hand-built camp included.
 */
UCLASS()
class DAENCOUNTERS_API ADABanditHideout : public ADADungeon
{
	GENERATED_BODY()

public:
	ADABanditHideout();
};

/** Caves the Rootrot has grown through, three storeys down. Can be changed or built by hand like any DADungeon. */
UCLASS()
class DAENCOUNTERS_API ADARootrotWarren : public ADADungeon
{
	GENERATED_BODY()

public:
	ADARootrotWarren();
};

/** A gate to a bandit hideout, with a boss lockout of its own. */
UCLASS(Blueprintable)
class DAENCOUNTERS_API ADABanditHideoutGate : public ADADungeonGate
{
	GENERATED_BODY()

public:
	ADABanditHideoutGate();
};

/** A gate to a Rootrot warren, with a boss lockout of its own. */
UCLASS(Blueprintable)
class DAENCOUNTERS_API ADARootrotWarrenGate : public ADADungeonGate
{
	GENERATED_BODY()

public:
	ADARootrotWarrenGate();
};

namespace DADungeonKinds
{
	/**
	 * For console commands: takes the word barrow, hideout or warren out of Args and leaves the rest in OutRest. A barrow if there
	 * is none. Never null.
	 */
	DAENCOUNTERS_API TSubclassOf<ADADungeon> TakeKind(const TArray<FString>& Args, TArray<FString>& OutRest);

	/** The gate that leads to a kind of dungeon. Never null. */
	DAENCOUNTERS_API TSubclassOf<ADADungeonGate> GateFor(TSubclassOf<ADADungeon> Kind);
}
