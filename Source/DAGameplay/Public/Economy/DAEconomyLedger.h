// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAEconomyLedger.generated.h"

/**
 * Point-in-time snapshot of the server's coin economy (faucets, sinks, wages, and live coin supply).
 */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDAEconomySnapshot
{
	GENERATED_BODY()

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int64 TotalFaucets = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int64 TotalSinks = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int64 WagesPaid = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int64 PlayerWalletSupply = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int64 BankVaultSupply = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int64 GuildTreasurySupply = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int64 MarketEscrowSupply = 0;

	/** Coin in the common purses of settlements. */
	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int64 TownTreasurySupply = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	int64 MarketFeesCollected = 0;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	FDateTime SampledAtUtc;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	TMap<FName, int64> FaucetsBySource;

	UPROPERTY(BlueprintReadOnly, Category = "Economy")
	TMap<FName, int64> SinksBySource;

	int64 GetNetFlow() const { return TotalFaucets - TotalSinks; }

	int64 GetTotalCoinSupply() const
	{
		return PlayerWalletSupply + BankVaultSupply + GuildTreasurySupply + MarketEscrowSupply + TownTreasurySupply;
	}

	FString FormatSummary(int32 TopSources = 5) const;
};

/**
 * Pure server-side coin flow ledger (testable without a UWorld).
 * Tracks faucets, sinks, and wages for the current window and cumulative totals.
 */
struct DAGAMEPLAY_API FDAEconomyLedger
{
public:
	void RecordFaucet(FName Source, int64 Amount);
	void RecordSink(FName Source, int64 Amount);
	void RecordWage(int64 Amount);

	FDAEconomySnapshot BuildSnapshot(
		int64 PlayerWalletSupply,
		int64 BankVaultSupply,
		int64 GuildTreasurySupply,
		int64 MarketEscrowSupply,
		int64 MarketFeesCollected,
		const FDateTime& NowUtc) const;

	void ResetWindow();

	int64 GetWindowFaucets() const { return WindowFaucets; }
	int64 GetWindowSinks() const { return WindowSinks; }
	int64 GetWindowWages() const { return WindowWages; }
	int64 GetLifetimeFaucets() const { return LifetimeFaucets; }
	int64 GetLifetimeSinks() const { return LifetimeSinks; }
	int64 GetLifetimeWages() const { return LifetimeWages; }

private:
	int64 WindowFaucets = 0;
	int64 WindowSinks = 0;
	int64 WindowWages = 0;
	TMap<FName, int64> WindowFaucetsBySource;
	TMap<FName, int64> WindowSinksBySource;

	int64 LifetimeFaucets = 0;
	int64 LifetimeSinks = 0;
	int64 LifetimeWages = 0;
};
