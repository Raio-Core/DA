// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DAEconomySubsystem.h"
#include "Bank/DABankVault.h"
#include "DAGameplay.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "GameFramework/PlayerState.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Market/DAMarketSubsystem.h"
#include "TimerManager.h"

UDAEconomySubsystem* UDAEconomySubsystem::Get(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDAEconomySubsystem>() : nullptr;
}

bool UDAEconomySubsystem::DoesSupportWorldType(const EWorldType::Type WorldType) const
{
	return WorldType == EWorldType::Game || WorldType == EWorldType::PIE;
}

bool UDAEconomySubsystem::IsServerWorld() const
{
	const UWorld* World = GetWorld();
	return World && World->GetNetMode() != NM_Client;
}

void UDAEconomySubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	if (!IsServerWorld())
	{
		return;
	}
	InWorld.GetTimerManager().SetTimer(
		HourlyLogTimerHandle,
		this,
		&UDAEconomySubsystem::HandleHourlyTimer,
		LogIntervalSeconds,
		true);
}

void UDAEconomySubsystem::Deinitialize()
{
	if (UWorld* World = GetWorld())
	{
		World->GetTimerManager().ClearTimer(HourlyLogTimerHandle);
	}
	HourlyHistory.Reset();
	Super::Deinitialize();
}

void UDAEconomySubsystem::RecordFaucet(FName Source, int64 Amount)
{
	if (IsServerWorld())
	{
		Ledger.RecordFaucet(Source, Amount);
	}
}

void UDAEconomySubsystem::RecordSink(FName Source, int64 Amount)
{
	if (IsServerWorld())
	{
		Ledger.RecordSink(Source, Amount);
	}
}

void UDAEconomySubsystem::RecordWage(int64 Amount)
{
	if (IsServerWorld())
	{
		Ledger.RecordWage(Amount);
	}
}

FDAEconomySnapshot UDAEconomySubsystem::CaptureSnapshot() const
{
	int64 WalletSupply = 0;
	int64 BankSupply = 0;
	int64 GuildSupply = 0;
	int64 EscrowSupply = 0;
	int64 MarketFees = 0;

	const UWorld* World = GetWorld();
	if (World && World->GetNetMode() != NM_Client)
	{
		if (const AGameStateBase* GS = World->GetGameState())
		{
			for (const APlayerState* PS : GS->PlayerArray)
			{
				if (!PS)
				{
					continue;
				}
				if (const UDAWalletComponent* Wallet = PS->FindComponentByClass<UDAWalletComponent>())
				{
					WalletSupply += Wallet->GetCoins();
				}
				if (const UDABankComponent* Bank = PS->FindComponentByClass<UDABankComponent>())
				{
					BankSupply += Bank->GetStoredCoins();
				}
			}
		}

		if (const UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
		{
			for (const TPair<FDAGuildId, FDAGuild>& Pair : Guilds->GetRoster().Guilds)
			{
				GuildSupply += Pair.Value.Treasury;
			}
		}

		if (const UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(this))
		{
			for (const FName RegionId : Markets->GetRegionIds())
			{
				if (const FDARegionalMarket* Market = Markets->FindMarket(RegionId))
				{
					MarketFees += Market->GetListingFeesCollected() + Market->GetSalesTaxCollected();
				}
			}
		}
	}

	FDAEconomySnapshot Snapshot = Ledger.BuildSnapshot(WalletSupply, BankSupply, GuildSupply, EscrowSupply, MarketFees, FDateTime::UtcNow());
	if (IsServerWorld())
	{
		OnGatherCoinSupply.Broadcast(Snapshot);
	}
	return Snapshot;
}

FDAEconomySnapshot UDAEconomySubsystem::FlushHourlyLog()
{
	const FDAEconomySnapshot Snapshot = CaptureSnapshot();
	if (!IsServerWorld())
	{
		return Snapshot;
	}

	UE_LOG(LogDAGameplay, Log, TEXT("[EconomyHourly] %s"), *Snapshot.FormatSummary());
	if (HourlyHistory.Num() >= MaxStoredSnapshots)
	{
		HourlyHistory.RemoveAt(0);
	}
	HourlyHistory.Add(Snapshot);
	Ledger.ResetWindow();
	return Snapshot;
}

void UDAEconomySubsystem::HandleHourlyTimer()
{
	FlushHourlyLog();
}
