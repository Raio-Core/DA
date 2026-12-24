// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DAEconomyLedger.h"

namespace DAEconomyLedgerPrivate
{
	FString FormatTopSources(const TMap<FName, int64>& Sources, int32 MaxCount)
	{
		if (Sources.IsEmpty() || MaxCount <= 0)
		{
			return TEXT("none");
		}
		TArray<TPair<FName, int64>> Sorted;
		Sorted.Reserve(Sources.Num());
		for (const TPair<FName, int64>& Entry : Sources)
		{
			Sorted.Add(Entry);
		}
		Sorted.Sort([](const TPair<FName, int64>& A, const TPair<FName, int64>& B)
		{
			if (A.Value != B.Value)
			{
				return A.Value > B.Value;
			}
			return A.Key.LexicalLess(B.Key);
		});

		TArray<FString> Parts;
		const int32 Count = FMath::Min(MaxCount, Sorted.Num());
		for (int32 Index = 0; Index < Count; ++Index)
		{
			Parts.Add(FString::Printf(TEXT("%s=%lld"), *Sorted[Index].Key.ToString(), Sorted[Index].Value));
		}
		return FString::Join(Parts, TEXT(", "));
	}
}

FString FDAEconomySnapshot::FormatSummary(int32 TopSources) const
{
	return FString::Printf(
		TEXT("Supply=%lld (wallets=%lld bank=%lld guilds=%lld escrow=%lld towns=%lld) | Faucets=%lld Sinks=%lld Net=%+lld Wages=%lld MarketFees=%lld | TopFaucets=[%s] | TopSinks=[%s]"),
		GetTotalCoinSupply(),
		PlayerWalletSupply,
		BankVaultSupply,
		GuildTreasurySupply,
		MarketEscrowSupply,
		TownTreasurySupply,
		TotalFaucets,
		TotalSinks,
		GetNetFlow(),
		WagesPaid,
		MarketFeesCollected,
		*DAEconomyLedgerPrivate::FormatTopSources(FaucetsBySource, TopSources),
		*DAEconomyLedgerPrivate::FormatTopSources(SinksBySource, TopSources));
}

void FDAEconomyLedger::RecordFaucet(FName Source, int64 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	const FName Key = Source.IsNone() ? FName(TEXT("Other")) : Source;
	WindowFaucets += Amount;
	LifetimeFaucets += Amount;
	WindowFaucetsBySource.FindOrAdd(Key) += Amount;
}

void FDAEconomyLedger::RecordSink(FName Source, int64 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	const FName Key = Source.IsNone() ? FName(TEXT("Other")) : Source;
	WindowSinks += Amount;
	LifetimeSinks += Amount;
	WindowSinksBySource.FindOrAdd(Key) += Amount;
}

void FDAEconomyLedger::RecordWage(int64 Amount)
{
	if (Amount <= 0)
	{
		return;
	}
	WindowWages += Amount;
	LifetimeWages += Amount;
}

FDAEconomySnapshot FDAEconomyLedger::BuildSnapshot(
	int64 PlayerWalletSupply,
	int64 BankVaultSupply,
	int64 GuildTreasurySupply,
	int64 MarketEscrowSupply,
	int64 MarketFeesCollected,
	const FDateTime& NowUtc) const
{
	FDAEconomySnapshot Snapshot;
	Snapshot.TotalFaucets = WindowFaucets;
	Snapshot.TotalSinks = WindowSinks;
	Snapshot.WagesPaid = WindowWages;
	Snapshot.PlayerWalletSupply = FMath::Max<int64>(0, PlayerWalletSupply);
	Snapshot.BankVaultSupply = FMath::Max<int64>(0, BankVaultSupply);
	Snapshot.GuildTreasurySupply = FMath::Max<int64>(0, GuildTreasurySupply);
	Snapshot.MarketEscrowSupply = FMath::Max<int64>(0, MarketEscrowSupply);
	Snapshot.MarketFeesCollected = FMath::Max<int64>(0, MarketFeesCollected);
	Snapshot.SampledAtUtc = NowUtc;
	Snapshot.FaucetsBySource = WindowFaucetsBySource;
	Snapshot.SinksBySource = WindowSinksBySource;
	return Snapshot;
}

void FDAEconomyLedger::ResetWindow()
{
	WindowFaucets = 0;
	WindowSinks = 0;
	WindowWages = 0;
	WindowFaucetsBySource.Reset();
	WindowSinksBySource.Reset();
}
