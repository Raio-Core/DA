// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Dungeon/DADungeonLockout.h"
#include "Subsystems/WorldSubsystem.h"
#include "DADungeonLockoutSubsystem.generated.h"

/**
 * Remembers which players have killed which dungeon's boss, and for how long that keeps it from them. Server only. Saved as the
 * world section "DADungeonLockouts", so offline players and restarts are covered. The rules are in Project Settings >
 * DarkAge Dungeons; UDADungeonInstanceSubsystem applies them at the gate.
 */
UCLASS()
class DAENCOUNTERS_API UDADungeonLockoutSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	/** Null on clients. */
	static UDADungeonLockoutSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	/** Both clocks, right now. */
	FDADungeonLockoutTime GetNow() const;

	/** Real seconds until Player can fight this dungeon's boss again, 0 = now. */
	double GetSecondsLeft(const FDAPlayerKey& Player, FName DungeonId) const;

	void Add(const FDAPlayerKey& Player, FName DungeonId, const FDADungeonBossKill& Kill) { Ledger.Add(Player, DungeonId, Kill); }

	/** An empty Player = everyone, None = every dungeon. Returns how many lockouts were lifted. */
	int32 Clear(const FDAPlayerKey& Player, FName DungeonId) { return Ledger.Clear(Player, DungeonId); }

	const FDADungeonLockoutLedger& GetLedger() const { return Ledger; }

private:
	FDADungeonLockoutLedger Ledger;
};
