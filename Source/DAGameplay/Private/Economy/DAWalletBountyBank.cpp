// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Economy/DAWalletBountyBank.h"
#include "DAPlayerState.h"
#include "Economy/DAWalletComponent.h"
#include "Engine/World.h"
#include "GameFramework/GameStateBase.h"
#include "Persistence/DAPersistenceSubsystem.h"

namespace DAWalletBountyBankPrivate
{
	/**
	 * Bounty escrow, refunds and owed payments are saved in the world checkpoint; the wallet is saved in the player's
	 * own record in the same checkpoint. A wallet whose record isn't loaded or isn't written (still loading, the load
	 * failed, a second login with the same ID, or a session-only ID while saving runs) must not trade coin with that
	 * saved world data, or the next restart would duplicate or lose it. Such a player counts as not connected: posts
	 * are refused and payments stay owed until they're properly back.
	 */
	bool CanUseWallet(const ADAPlayerState& PlayerState, bool bKeyIsStable)
	{
		if (!UDAPersistenceSubsystem::IsPlayerReadyToTrade(&PlayerState))
		{
			return false;
		}
		const UDAPersistenceSubsystem* Persistence = UDAPersistenceSubsystem::GetServer(&PlayerState);
		return bKeyIsStable || !Persistence || Persistence->GetState() != EDAPersistenceState::Running;
	}
}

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
				bool bStable = false;
				if (FDAPlayerKey::FromPlayerState(DAState, &bStable) == Key)
				{
					return DAWalletBountyBankPrivate::CanUseWallet(*DAState, bStable) ? DAState->GetWalletComponent() : nullptr;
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

