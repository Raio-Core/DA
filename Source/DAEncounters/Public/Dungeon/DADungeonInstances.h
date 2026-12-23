// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeonGate.h"
#include "Dungeon/DADungeonLockout.h"
#include "Engine/TimerHandle.h"
#include "Infamy/DAInfamyTypes.h"
#include "Parties/DAPartyTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "UObject/SoftObjectPath.h"
#include "DADungeonInstances.generated.h"

class ADAEnemyCharacter;
class ADAPlayerState;
class APawn;

/** Who keeps a party from the boss, and for how long. */
struct FDADungeonLockedOut
{
	/** The one with the longest wait. */
	FString Player;
	/** Real seconds; 0 = nobody is locked out. */
	double SecondsLeft = 0.0;
};

/**
 * The dungeons open right now, one per party and gate. Server only.
 *
 * A party's dungeon is built high above its gate (Project Settings > DarkAge Dungeons), past the distance at which anyone on
 * the ground is sent it. Straight above, so the map, the nearest respawn shrine and the loaded part of the world stay right.
 * Who is inside is read from where players stand, so deaths, disconnects and admin teleports need no extra handling.
 * Not saved: after a restart nobody is inside, because player positions are not saved either.
 */
UCLASS()
class DAENCOUNTERS_API UDADungeonInstanceSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDADungeonInstanceSubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void Deinitialize() override;

	/**
	 * Server: takes Player and the party members near Gate inside, opening a dungeon if the party has none there. A party is
	 * locked out while any member who comes along is: Project Settings > DarkAge Dungeons says whether the boss then stays away
	 * or the gate stays shut. OutLocked is filled when the result is LockedOut.
	 */
	EDADungeonEntryResult Enter(ADADungeonGate& Gate, ADAPlayerState& Player, FDADungeonLockedOut* OutLocked = nullptr);

	/** Server: puts Player back where they stood when they went in. False if Exit belongs to no open dungeon. */
	bool Leave(const ADADungeonExit& Exit, ADAPlayerState& Player, APawn& Pawn);

	int32 GetOpenCount() const { return Instances.Num(); }

	/** The lowest spot above Gate at least Spacing away from everything in Taken. Pure. */
	static FVector FindFreeSpot(const FVector& Gate, double Height, double Spacing, const TArray<FVector>& Taken);

private:
	struct FInstance
	{
		TWeakObjectPtr<ADADungeon> Dungeon;
		/** False for a dungeon that stands in the level: it stays when the instance closes. */
		bool bSpawned = false;
		/** A path, because the gate may be streamed out and in again. */
		FSoftObjectPath Gate;
		FDAPartyId Party;
		/** Set when the player went in without a party. */
		FDAPlayerKey Solo;
		/** The gate's, for boss lockouts. */
		FName DungeonId;
		/** Everyone who has gone in, whether or not they have left again. */
		TSet<FDAPlayerKey> Entered;
		/** Set once this party has killed the boss: whoever comes in later is locked out from the same moment. */
		TOptional<FDADungeonBossKill> BossKill;
		/** Where each player stood when they went in. */
		TMap<FDAPlayerKey, FTransform> Returns;
		FTransform FallbackReturn;
		FTransform Arrival;
		TArray<TWeakObjectPtr<ADADungeonExit>> Exits;
		float CloseWhenEmptySeconds = 300.f;
		/** World seconds since when nobody is inside; negative while someone is. */
		double EmptySince = -1.0;
	};

	bool Open(ADADungeonGate& Gate, bool bBossAway, FInstance& OutInstance);

	/** The boss of an open dungeon died: starts the party's lockout. */
	UFUNCTION()
	void HandleBossDefeated(ADAEnemyCharacter* Boss);

	void Close(int32 Index);
	void CloseEmpty();
	int32 CountInside(const FInstance& Instance) const;

	TArray<FInstance> Instances;
	FTimerHandle CloseTimer;
};
