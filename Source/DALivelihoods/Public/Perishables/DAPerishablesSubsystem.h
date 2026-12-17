// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "Perishables/DAPerishables.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAPerishablesSubsystem.generated.h"

class APlayerState;

/**
 * Makes food go off on the world clock. Every PerishablesCheckSeconds the server reconciles each player's inventory
 * (and NPC stock, if enabled) with a ledger of when each perishable unit arrived, and turns units past their shelf
 * life into their spoiled form. Server only; clients just see their replicated inventory change.
 *
 * Known gap: ledgers are not saved, so after a server restart everything held counts as fresh.
 */
UCLASS()
class DALIVELIHOODS_API UDAPerishablesSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAPerishablesSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** The world clock in hours: the NPC simulation's time, or scaled world time when it is not running. */
	double GetWorldHours() const;

	/** Runs a pass now (debug, tests with a world). */
	void RunPass();

	/** Hours until the oldest unit of ItemId held by Player spoils; negative if none is tracked. Server only. */
	double GetHoursUntilSpoil(const APlayerState* Player, FName ItemId) const;

private:
	TMap<TWeakObjectPtr<const APlayerState>, FDAPerishableLedger> PlayerLedgers;
	TMap<FDANpcId, FDAPerishableLedger> NpcLedgers;
	FTimerHandle PassTimer;
};
