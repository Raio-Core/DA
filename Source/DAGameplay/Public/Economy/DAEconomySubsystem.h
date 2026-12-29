// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Economy/DAEconomyAudit.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomyLedger.h"
#include "Economy/DAMarketStabiliser.h"
#include "Economy/DATradeWatch.h"
#include "DAEconomySubsystem.generated.h"

struct FDAMarketFill;
struct FDATraderId;

/** Asks systems outside this module to add the coin they hold to a snapshot. Add to the supply figures only. */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnGatherCoinSupply, FDAEconomySnapshot& /*Snapshot*/);

/**
 * Asks systems outside this module to add what they hold, by journal holder, for reconciliation. Add only holders
 * measured in full (every account of that class, online or not), such as StallBooks and TownTreasuries.
 */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnGatherHoldings, TMap<FName, int64>& /*CoinByHolder*/);

/** A flag opened for review. Admin tools listen. */
DECLARE_MULTICAST_DELEGATE_OneParam(FDAOnEconomyFlagOpened, const FDAEconomyFlag& /*Flag*/);

/**
 * Server-only economy subsystem.
 *
 *  - Telemetry: coin faucets, sinks, wages and live coin supply, with an hourly snapshot for balancing.
 *  - The fair economy watch (Docs/TDD/28-Fair-Economy-and-Audits.md): a double-entry journal every wallet change and
 *    every market, shop and stall trade posts to; audits that check it balances, that every flow is named and that
 *    holders hold what the journal says; the market books checking their own invariants; and a trade watch scoring
 *    collusion, wash trading, funnelling and manipulation. Findings become flags for admins. Nothing acts on a flag.
 *  - Market stabilisers: a fee controller that leans every region's fees against inflation or deflation, and caravans
 *    that carry goods between regions when the price gap is wide. Both act on the whole market, never on one trader.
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

	// ---- Fair economy watch ----

	/** Posts a coin change at Holder under the reason in force (FDAEconomyReasonScope). Server only. */
	void PostCoin(FName Holder, int64 Delta);
	/** Posts a coin change at Holder under Reason. */
	void PostCoinAs(FName Reason, FName Holder, int64 Delta);
	/** Posts a change in goods at Holder under Reason. */
	void PostItemAs(FName Reason, FName Holder, FName ItemId, int64 Delta);

	/** The journal holder for a trader's coin (bGoods false) or goods (true): player, NPC or caravan. */
	static FName HolderForTrader(const FDATraderId& Trader, bool bGoods);

	/** Records a trade between two traders for the trade watch. Time is filled in here. */
	void ObserveTrade(FDATradeObservation Trade);

	/** Runs one audit now: journal, reconciliation, market invariants, trade watch. Returns this round's findings. */
	TArray<FDAEconomyFinding> RunAudit();

	/** Takes a fresh measure of every holder as the new baseline and zeroes the journal balances. */
	void Rebase();

	/** Runs one stabiliser round now (fee controller and caravans). */
	void RunStabilisers();

	/** Marks a flag as seen. */
	bool AcknowledgeFlag(const FString& Key) { return Auditor.Acknowledge(Key); }

	/** Seconds on the economy's own clock, which survives restarts. */
	double GetEconomyClock() const;

	const FDAEconomyJournal& GetJournal() const { return Journal; }
	const FDAEconomyAuditor& GetAuditor() const { return Auditor; }
	const FDATradeWatch& GetTradeWatch() const { return TradeWatch; }
	const FDACaravanState& GetCaravans() const { return Caravans; }
	float GetFeeScale() const { return FeeScale; }

	/** What every fully measured holder holds now. */
	TMap<FName, int64> MeasureHoldings() const;

	/** Systems in other modules add the holders they measure in full. */
	FDAOnGatherHoldings OnGatherHoldings;

	FDAOnEconomyFlagOpened OnFlagOpened;

	const TArray<FDAEconomySnapshot>& GetHourlyHistory() const { return HourlyHistory; }
	const FDAEconomyLedger& GetLedger() const { return Ledger; }

	/** Interval in real seconds between automatic hourly economy logs (default 3600s). */
	static constexpr float LogIntervalSeconds = 3600.f;
	static constexpr int32 MaxStoredSnapshots = 168;

private:
	bool IsServerWorld() const;
	void HandleHourlyTimer();
	void HandleTrade(FName RegionId, const FDAMarketFill& Fill);
	void ApplyFeeScale();
	void RunCaravans();
	bool ImportSaved(uint32 SavedVersion, const TArray<uint8>& Data, FString& OutError);
	void WriteSave(TArray<uint8>& OutData) const;

	FDAEconomyLedger Ledger;
	TArray<FDAEconomySnapshot> HourlyHistory;
	FTimerHandle HourlyLogTimerHandle;

	FDAEconomyJournal Journal;
	FDAEconomyAuditor Auditor;
	FDATradeWatch TradeWatch;
	FDACaravanState Caravans;
	float FeeScale = 1.f;
	/** Coin made minus destroyed in the last audit window, per real second, for the fee controller. */
	double NetFlowPerSecond = 0.0;
	double LastAuditClock = -1.0;
	/** Each region's fees as its data set them, before the controller scaled them. */
	TMap<FName, TPair<int32, int32>> BaseFees;
	/** The economy clock as saved, and the world time it was loaded at. */
	double ClockAtLoad = 0.0;
	double WorldTimeAtLoad = 0.0;
	FTimerHandle AuditTimerHandle;
	FTimerHandle StabiliserTimerHandle;
	FDelegateHandle TradeHandle;
};
