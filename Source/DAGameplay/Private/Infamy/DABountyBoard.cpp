// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DABountyBoard.h"

const FDABounty* FDABountyBoard::Find(int64 BountyId) const
{
	return Bounties.FindByPredicate([BountyId](const FDABounty& Bounty) { return Bounty.BountyId == BountyId; });
}

const FDABounty* FDABountyBoard::FindSystemBounty(const FDAPlayerKey& Target) const
{
	return Bounties.FindByPredicate([&Target](const FDABounty& Bounty)
	{
		return Bounty.Source == EDABountySource::System && Bounty.Target == Target;
	});
}

bool FDABountyBoard::HasBountyOn(const FDAPlayerKey& Target) const
{
	return Bounties.ContainsByPredicate([&Target](const FDABounty& Bounty) { return Bounty.Target == Target; });
}

TArray<FDABounty> FDABountyBoard::GetBountiesOn(const FDAPlayerKey& Target) const
{
	TArray<FDABounty> Result;
	for (const FDABounty& Bounty : Bounties)
	{
		if (Bounty.Target == Target)
		{
			Result.Add(Bounty);
		}
	}
	return Result;
}

int64 FDABountyBoard::GetTotalRewardOn(const FDAPlayerKey& Target) const
{
	int64 Total = 0;
	for (const FDABounty& Bounty : Bounties)
	{
		Total += Bounty.Target == Target ? Bounty.GetTotalReward() : 0;
	}
	return Total;
}

int32 FDABountyBoard::CountActiveFundedBy(const FDAPlayerKey& Funder) const
{
	int32 Count = 0;
	for (const FDABounty& Bounty : Bounties)
	{
		Count += (Bounty.Source == EDABountySource::Player && Bounty.Funder == Funder) ? 1 : 0;
	}
	return Count;
}

int64 FDABountyBoard::PostOrRaiseSystemBounty(const FDAPlayerKey& Target, EDAInfamyTier Tier, int64 Reward, double Now)
{
	Reward = FMath::Max<int64>(0, Reward);
	for (FDABounty& Bounty : Bounties)
	{
		if (Bounty.Source == EDABountySource::System && Bounty.Target == Target)
		{
			if (Tier > Bounty.Tier)
			{
				Bounty.Tier = Tier;
			}
			Bounty.MintedReward = FMath::Max(Bounty.MintedReward, Reward);
			return Bounty.BountyId;
		}
	}

	FDABounty& Bounty = Bounties.AddDefaulted_GetRef();
	Bounty.BountyId = NextBountyId++;
	Bounty.Target = Target;
	Bounty.Source = EDABountySource::System;
	Bounty.MintedReward = Reward;
	Bounty.Tier = Tier;
	Bounty.PostedAt = Now;
	Bounty.ExpiresAt = 0.0;
	return Bounty.BountyId;
}

int64 FDABountyBoard::AddPlayerBounty(const FDAPlayerKey& Funder, const FDAPlayerKey& Target, int64 EscrowedCoins, double Now, double ExpiresAt)
{
	FDABounty& Bounty = Bounties.AddDefaulted_GetRef();
	Bounty.BountyId = NextBountyId++;
	Bounty.Target = Target;
	Bounty.Source = EDABountySource::Player;
	Bounty.Funder = Funder;
	Bounty.EscrowedCoins = FMath::Max<int64>(0, EscrowedCoins);
	Bounty.PostedAt = Now;
	Bounty.ExpiresAt = ExpiresAt;
	return Bounty.BountyId;
}

bool FDABountyBoard::Remove(int64 BountyId, FDABounty* OutRemoved)
{
	const int32 Index = Bounties.IndexOfByPredicate([BountyId](const FDABounty& Bounty) { return Bounty.BountyId == BountyId; });
	if (Index == INDEX_NONE)
	{
		return false;
	}
	if (OutRemoved)
	{
		*OutRemoved = Bounties[Index];
	}
	Bounties.RemoveAt(Index);
	return true;
}

bool FDABountyBoard::WithdrawSystemBounty(const FDAPlayerKey& Target)
{
	const FDABounty* Existing = FindSystemBounty(Target);
	return Existing ? Remove(Existing->BountyId) : false;
}

void FDABountyBoard::RemoveExpired(double Now, TArray<FDABounty>& OutExpired)
{
	for (int32 Index = Bounties.Num() - 1; Index >= 0; --Index)
	{
		const FDABounty& Bounty = Bounties[Index];
		if (Bounty.ExpiresAt > 0.0 && Now >= Bounty.ExpiresAt)
		{
			OutExpired.Insert(Bounty, 0);
			Bounties.RemoveAt(Index);
		}
	}
}
