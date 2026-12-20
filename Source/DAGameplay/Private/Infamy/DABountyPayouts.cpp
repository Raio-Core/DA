// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DABountyPayouts.h"

bool FDABountyPayouts::Pay(IDABountyCoinBank* Bank, const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason)
{
	if (Amount <= 0 || !Player.IsValid())
	{
		return false;
	}
	if (Bank && Bank->GiveCoins(Player, Amount, Reason))
	{
		return true;
	}
	FDAOwedBountyPayment& Payment = Owed.AddDefaulted_GetRef();
	Payment.Player = Player;
	Payment.Amount = Amount;
	Payment.Reason = Reason;
	return false;
}

int32 FDABountyPayouts::PayOwed(IDABountyCoinBank* Bank)
{
	if (!Bank || Owed.IsEmpty())
	{
		return 0;
	}
	return Owed.RemoveAll([Bank](const FDAOwedBountyPayment& Payment)
	{
		return Bank->GiveCoins(Payment.Player, Payment.Amount, Payment.Reason);
	});
}

int64 FDABountyPayouts::GetOwedCoins(const FDAPlayerKey& Player) const
{
	int64 Total = 0;
	for (const FDAOwedBountyPayment& Payment : Owed)
	{
		Total += Payment.Player == Player ? Payment.Amount : 0;
	}
	return Total;
}

int64 FDABountyPayouts::GetTotalOwed() const
{
	int64 Total = 0;
	for (const FDAOwedBountyPayment& Payment : Owed)
	{
		Total += Payment.Amount;
	}
	return Total;
}

EDAPostBountyResult FDABountyPayouts::PostPlayerBounty(FDAInfamyLedger& Ledger, IDABountyCoinBank* Bank, const FDAPlayerKey& Funder,
	const FDAPlayerKey& Target, int64 Coins, double Now, const FDAInfamyRules& Rules, int64* OutBountyId)
{
	if (OutBountyId)
	{
		*OutBountyId = 0;
	}
	const EDAPostBountyResult Check = Ledger.CanPostPlayerBounty(Funder, Target, Coins, Rules);
	if (Check != EDAPostBountyResult::Success)
	{
		return Check;
	}
	if (!Bank)
	{
		return EDAPostBountyResult::NoCoinBank;
	}
	// Escrow first: the bounty goes up only once the coins have really left the funder.
	if (!Bank->TakeCoins(Funder, Coins, EDABountyCoinReason::PlayerBountyEscrow))
	{
		return EDAPostBountyResult::NotEnoughCoins;
	}
	const int64 BountyId = Ledger.AddPlayerBounty(Funder, Target, Coins, Now, Rules);
	if (BountyId == 0)
	{
		Pay(Bank, Funder, Coins, EDABountyCoinReason::PlayerBountyRefund);
		return EDAPostBountyResult::InvalidPlayer;
	}
	if (OutBountyId)
	{
		*OutBountyId = BountyId;
	}
	return EDAPostBountyResult::Success;
}

FDABountyClaimPayout FDABountyPayouts::PayClaims(const FDAKillResolution& Result, const FDAPlayerKey& Victim, IDABountyCoinBank* Bank)
{
	FDABountyClaimPayout Payout;
	Payout.EarnedPerClaim.Reserve(Result.Claims.Num());

	// A kill has one hunter, so the forfeit goes with the first automatic bounty claimed.
	bool bForfeitDone = Result.TargetForfeitBasisPoints <= 0;
	for (const FDABountyClaim& Claim : Result.Claims)
	{
		int64 Earned = 0;
		if (Claim.Bounty.EscrowedCoins > 0)
		{
			Pay(Bank, Claim.Hunter, Claim.Bounty.EscrowedCoins, EDABountyCoinReason::BountyRewardEscrow);
			Earned += Claim.Bounty.EscrowedCoins;
		}
		if (Claim.Bounty.MintedReward > 0)
		{
			Pay(Bank, Claim.Hunter, Claim.Bounty.MintedReward, EDABountyCoinReason::BountyRewardMinted);
			Earned += Claim.Bounty.MintedReward;
		}
		if (!bForfeitDone && Claim.Bounty.Source == EDABountySource::System)
		{
			bForfeitDone = true;
			if (Bank && Victim.IsValid() && Victim != Claim.Hunter)
			{
				const int64 Forfeit = ApplyBasisPoints(Bank->GetCoins(Victim), Result.TargetForfeitBasisPoints);
				// Taken before it is given: if the victim's wallet refuses, nothing moves.
				if (Forfeit > 0 && Bank->TakeCoins(Victim, Forfeit, EDABountyCoinReason::TargetForfeit))
				{
					Pay(Bank, Claim.Hunter, Forfeit, EDABountyCoinReason::TargetForfeit);
					Earned += Forfeit;
					Payout.ForfeitTaken = Forfeit;
				}
			}
		}
		Payout.EarnedPerClaim.Add(Earned);
	}
	return Payout;
}

int64 FDABountyPayouts::RefundExpired(const TArray<FDABounty>& Expired, IDABountyCoinBank* Bank)
{
	int64 Refunded = 0;
	for (const FDABounty& Bounty : Expired)
	{
		if (Bounty.EscrowedCoins > 0 && Bounty.Funder.IsValid())
		{
			Pay(Bank, Bounty.Funder, Bounty.EscrowedCoins, EDABountyCoinReason::PlayerBountyRefund);
			Refunded += Bounty.EscrowedCoins;
		}
	}
	return Refunded;
}

int64 FDABountyPayouts::ApplyBasisPoints(int64 Coins, int32 BasisPoints)
{
	if (Coins <= 0 || BasisPoints <= 0)
	{
		return 0;
	}
	const int64 Bps = FMath::Min(BasisPoints, 10000);
	return (Coins / 10000) * Bps + ((Coins % 10000) * Bps) / 10000;
}
