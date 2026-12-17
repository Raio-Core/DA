// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DAWalletBountyBank.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"

FDAWalletBountyBank::FDAWalletBountyBank(UWorld* InWorld)
{
	TWeakObjectPtr<UWorld> WeakWorld(InWorld);
	Lookup = [WeakWorld](const FDAPlayerKey& Key) -> UDAWalletComponent*
	{
		const UWorld* World = WeakWorld.Get();
		const AGameStateBase* GameState = World ? World->GetGameState() : nullptr;
		if (!GameState || !Key.IsValid())
		{
			return nullptr;
		}
		for (APlayerState* PlayerState : GameState->PlayerArray)
		{
			if (const ADAPlayerState* DAState = Cast<ADAPlayerState>(PlayerState))
			{
				if (FDAPlayerKey::FromPlayerState(DAState) == Key)
				{
					return DAState->GetWalletComponent();
				}
			}
		}
		return nullptr;
	};
}

FDAWalletBountyBank::FDAWalletBountyBank(FWalletLookup InLookup)
	: Lookup(MoveTemp(InLookup))
{
}

int64 FDAWalletBountyBank::GetCoins(const FDAPlayerKey& Player) const
{
	const UDAWalletComponent* Wallet = Lookup ? Lookup(Player) : nullptr;
	return Wallet ? Wallet->GetCoins() : 0;
}

bool FDAWalletBountyBank::TakeCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason)
{
	if (Amount < 0)
	{
		return false;
	}
	UDAWalletComponent* Wallet = Lookup ? Lookup(Player) : nullptr;
	// RemoveCoins refuses (and changes nothing) when the wallet can't cover Amount.
	return Wallet && Wallet->RemoveCoins(Amount);
}

bool FDAWalletBountyBank::GiveCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason)
{
	if (Amount < 0)
	{
		return false;
	}
	UDAWalletComponent* Wallet = Lookup ? Lookup(Player) : nullptr;
	// AddCoins refuses (and changes nothing) past the purse cap. Offline players return false: the reward stays owed.
	return Wallet && Wallet->AddCoins(Amount);
}

FDAWalletGuildBank::FDAWalletGuildBank(FWalletLookup InLookup, TFunction<bool()> InIsSafe)
	: Wallets(MoveTemp(InLookup))
	, IsSafe(MoveTemp(InIsSafe))
{
}

FDAWalletGuildBank::FDAWalletGuildBank(UWorld* InWorld, TFunction<bool()> InIsSafe)
	: Wallets(InWorld)
	, IsSafe(MoveTemp(InIsSafe))
{
}

bool FDAWalletGuildBank::TakeFromPlayer(const FDAPlayerKey& Player, int64 Amount)
{
	return IsSafe && IsSafe() && Wallets.TakeCoins(Player, Amount, EDABountyCoinReason::PlayerBountyEscrow);
}

bool FDAWalletGuildBank::GiveToPlayer(const FDAPlayerKey& Player, int64 Amount)
{
	return IsSafe && IsSafe() && Wallets.GiveCoins(Player, Amount, EDABountyCoinReason::BountyRewardMinted);
}

