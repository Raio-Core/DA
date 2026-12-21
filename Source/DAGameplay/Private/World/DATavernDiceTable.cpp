// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "World/DATavernDiceTable.h"
#include "Components/StaticMeshComponent.h"
#include "DAPlayerState.h"
#include "Dice/DADiceSubsystem.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"

FDATavernDiceRoundResult FDATavernDiceLogic::PlayRound(const int64 PlayerCoins, const int64 Wager, FRandomStream& Stream)
{
	FDATavernDiceRoundResult Result;
	if (Wager <= 0 || PlayerCoins < Wager)
	{
		return Result;
	}

	Result.bValid = true;
	Result.PlayerRoll = UDADiceSubsystem::RollDice(2, 6, 0, &Stream);
	Result.HouseRoll = UDADiceSubsystem::RollDice(2, 6, 0, &Stream);
	if (Result.PlayerRoll > Result.HouseRoll)
	{
		Result.CoinDelta = Wager;
	}
	else if (Result.PlayerRoll < Result.HouseRoll)
	{
		Result.CoinDelta = -Wager;
	}
	else
	{
		Result.CoinDelta = 0;
	}
	return Result;
}

ADATavernDiceTable::ADATavernDiceTable()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	SetNetUpdateFrequency(1.f);
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
}

FText ADATavernDiceTable::GetInteractionPrompt(const APawn* Interactor) const
{
	return FText::Format(
		NSLOCTEXT("DarkAge", "TavernDicePrompt", "Roll 2d6 (Wager {0} Coin)"),
		FText::AsNumber(WagerCoin));
}

void ADATavernDiceTable::OnInteractLocal(APawn* Interactor)
{
	if (UDAInteractionComponent* Interaction = UDAInteractionComponent::FindFor(Interactor))
	{
		Interaction->RequestInteract(this);
	}
}

EDAInteractResult ADATavernDiceTable::ServerInteract(ADAPlayerState& Player, APawn& Pawn)
{
	if (!HasAuthority())
	{
		return EDAInteractResult::InvalidTarget;
	}

	UDAWalletComponent* Wallet = Player.GetWalletComponent();
	if (!Wallet)
	{
		return EDAInteractResult::InvalidTarget;
	}

	const UWorld* World = GetWorld();
	const double NowSeconds = World ? World->GetTimeSeconds() : 0.0;
	if (const double* LastPlay = LastPlayByPlayer.Find(&Player))
	{
		if (NowSeconds - *LastPlay < PerPlayerCooldownSeconds)
		{
			return EDAInteractResult::TooFrequent;
		}
	}

	if (!Wallet->CanAfford(WagerCoin))
	{
		return EDAInteractResult::MissingRequirement;
	}
	LastPlayByPlayer.Add(&Player, NowSeconds);

	++RoundCounter;
	const uint64 Seed = (static_cast<uint64>(GetTypeHash(GetFName())) << 32)
		^ (static_cast<uint64>(RoundCounter) * 0x9E3779B97F4A7C15ull)
		^ static_cast<uint64>(GFrameCounter);
	FRandomStream Stream(static_cast<int32>(Seed ^ (Seed >> 32)));

	const FDATavernDiceRoundResult Round = FDATavernDiceLogic::PlayRound(Wallet->GetCoins(), WagerCoin, Stream);
	if (!Round.bValid)
	{
		return EDAInteractResult::MissingRequirement;
	}

	if (Round.CoinDelta > 0)
	{
		Wallet->AddCoins(Round.CoinDelta);
	}
	else if (Round.CoinDelta < 0)
	{
		Wallet->RemoveCoins(-Round.CoinDelta);
	}

	OnDiceRoundPlayed(Round.PlayerRoll, Round.HouseRoll, Round.CoinDelta);
	return EDAInteractResult::Ok;
}
