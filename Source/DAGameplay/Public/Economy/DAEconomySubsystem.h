// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Economy/DAEconomyLedger.h"
#include "DAEconomySubsystem.generated.h"

/** Asks systems outside this module to add the coin they hold to a snapshot. Add to the supply figures only. */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnGatherCoinSupply, FDAEconomySnapshot& /*Snapshot*/);

/**
 * Server-only economy telemetry subsystem: tracks coin faucets, sinks, wages, and live coin supply,
 * and logs an hourly snapshot for balancing.
 */
UCLASS()
class DAGAMEPLAY_API UDAEconomySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAEconomySubsystem* Get(const UObject* WorldContextObject);

	virtual bool DoesSupportWorldType(const EWorldType::Type WorldType) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Economy")
	void RecordFaucet(FName Source, int64 Amount);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Economy")
	void RecordSink(FName Source, int64 Amount);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Economy")
	void RecordWage(int64 Amount);

	/** Builds a live snapshot without resetting the current window. */
	UFUNCTION(BlueprintPure, Category = "Economy")
	FDAEconomySnapshot CaptureSnapshot() const;

	/** Logs the current window snapshot, appends it to HourlyHistory, and resets the window. */
	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "Economy")
	FDAEconomySnapshot FlushHourlyLog();

	/** Fires each time a snapshot is taken: town treasuries and market stalls add what they hold here. */
	FDAOnGatherCoinSupply OnGatherCoinSupply;

	const TArray<FDAEconomySnapshot>& GetHourlyHistory() const { return HourlyHistory; }
	const FDAEconomyLedger& GetLedger() const { return Ledger; }

	/** Interval in real seconds between automatic hourly economy logs (default 3600s). */
	static constexpr float LogIntervalSeconds = 3600.f;
	static constexpr int32 MaxStoredSnapshots = 168;

private:
	bool IsServerWorld() const;
	void HandleHourlyTimer();

	FDAEconomyLedger Ledger;
	TArray<FDAEconomySnapshot> HourlyHistory;
	FTimerHandle HourlyLogTimerHandle;
};
