// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DAInfamyTypes.h"
#include "DABountyBoard.generated.h"

/** Who put a bounty up. */
UENUM(BlueprintType)
enum class EDABountySource : uint8
{
	/** Posted by the server when the target's infamy crossed a tier. Its reward is minted on claim. */
	System,
	/** Funded by a player. The coins were taken from the funder when posted and are held by the board. */
	Player,
};

/** Why a kill didn't claim a bounty. */
UENUM(BlueprintType)
enum class EDABountyClaimBlock : uint8
{
	None,
	/** No player made the kill (creature, fall, suicide). */
	NoHunter,
	HunterIsTarget,
	/** A funder can't collect their own bounty. */
	HunterIsFunder,
	/** The hunter is the target's (or funder's) alt or guildmate, as far as the association check can tell. */
	Associated,
	/** Too many kills of this target by this hunter inside the repeat-kill window. */
	RepeatKills,
	/** This hunter claimed on this target too recently. */
	ClaimCooldown,
	/** The bounty's terms don't allow this (a kill on an alive-only bounty, a capture on a dead-only one). */
	Terms,
};

/** Result of asking to post a player-funded bounty. */
UENUM(BlueprintType)
enum class EDAPostBountyResult : uint8
{
	Success,
	InvalidPlayer,
	FunderIsTarget,
	BelowMinimum,
	TooManyActiveBounties,
	/** No coin bank is connected, so nothing can be escrowed. */
	NoCoinBank,
	/** The funder doesn't have the coins (or the bank refused). */
	NotEnoughCoins,
	NoAuthority,
};

/** One bounty on one player. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDABounty
{
	GENERATED_BODY()

	/** Unique per server run; 0 means none. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	int64 BountyId = 0;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	FDAPlayerKey Target;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	EDABountySource Source = EDABountySource::System;

	/** Empty for system bounties. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	FDAPlayerKey Funder;

	/** Coins taken from the funder and held until claim or refund (player bounties). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	int64 EscrowedCoins = 0;

	/** Coins to mint on claim (system bounties). */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	int64 MintedReward = 0;

	/** System bounties: the tier this bounty stands for now. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	EDAInfamyTier Tier = EDAInfamyTier::Clean;

	/** Server clock seconds. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	double PostedAt = 0.0;

	/** Server clock seconds; 0 = never expires. */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	double ExpiresAt = 0.0;

	int64 GetTotalReward() const { return EscrowedCoins + MintedReward; }
};

/** Every open bounty on the server. Plain data. */
USTRUCT(BlueprintType)
struct DAGAMEPLAY_API FDABountyBoard
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	TArray<FDABounty> Bounties;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "Bounty")
	int64 NextBountyId = 1;

	const FDABounty* Find(int64 BountyId) const;
	const FDABounty* FindSystemBounty(const FDAPlayerKey& Target) const;
	bool HasBountyOn(const FDAPlayerKey& Target) const;

	/** Copies of every bounty on Target, oldest first. */
	TArray<FDABounty> GetBountiesOn(const FDAPlayerKey& Target) const;

	/** Sum of all rewards on Target (escrow plus minted). */
	int64 GetTotalRewardOn(const FDAPlayerKey& Target) const;

	int32 CountActiveFundedBy(const FDAPlayerKey& Funder) const;

	/**
	 * Posts the target's system bounty at Tier with Reward, or raises the existing one. Never lowers an existing one.
	 * Returns its ID.
	 */
	int64 PostOrRaiseSystemBounty(const FDAPlayerKey& Target, EDAInfamyTier Tier, int64 Reward, double Now);

	/** Adds a player-funded bounty whose coins the caller has already escrowed. Returns its ID. */
	int64 AddPlayerBounty(const FDAPlayerKey& Funder, const FDAPlayerKey& Target, int64 EscrowedCoins, double Now, double ExpiresAt);

	/** Removes a bounty, copying it into OutRemoved. False when there is no such bounty. */
	bool Remove(int64 BountyId, FDABounty* OutRemoved = nullptr);

	/** Removes the target's system bounty, if any. */
	bool WithdrawSystemBounty(const FDAPlayerKey& Target);

	/** Removes bounties whose time is up and hands them back so escrow can be refunded. */
	void RemoveExpired(double Now, TArray<FDABounty>& OutExpired);
};

/** What a coin movement is for, so the economy can log faucets and sinks separately. */
enum class EDABountyCoinReason : uint8
{
	/** Funder -> board, when a player-funded bounty goes up. */
	PlayerBountyEscrow,
	/** Board -> funder, when a player-funded bounty expires unclaimed. */
	PlayerBountyRefund,
	/** Board -> hunter: escrow from a player-funded bounty. */
	BountyRewardEscrow,
	/** New coins -> hunter: the reward of an automatic bounty. A faucet. */
	BountyRewardMinted,
	/** Target -> hunter: share of the target's coins when an automatic bounty is claimed. */
	TargetForfeit,
	/** Outlaw -> nowhere: a crown fine. A sink. */
	CrownFine,
	/** Outlaw -> victim: blood-price. */
	BloodPrice,
	/** Prisoner -> nowhere: a stake lost at the prison tables. A sink. */
	PrisonWager,
	/** New coins -> prisoner: a stake back and as much again on a win. The tables stay a net sink (see FDAJusticeRules). */
	PrisonWinnings,
	/** Released prisoner -> keepers: the fee to have their gear back. A sink. */
	GearFee,
	/** Prisoner -> a keeper's pocket: a bribe for their gear. A sink. */
	GearBribe,
};

/**
 * Where bounty coins come from and go to. Coins live on the regional-markets stack (wallet on the player state),
 * not here, so the infamy system talks to coins only through this interface. Implementations must be all-or-nothing
 * and server-only. The infamy subsystem never trusts a client for any of these calls.
 */
class DAGAMEPLAY_API IDABountyCoinBank
{
public:
	virtual ~IDABountyCoinBank() = default;

	/** Coins Player has that can be taken right now. 0 when unknown (for example offline). */
	virtual int64 GetCoins(const FDAPlayerKey& Player) const = 0;

	/** Takes exactly Amount from Player. False and no change when they don't have it. */
	virtual bool TakeCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason) = 0;

	/**
	 * Gives Amount to Player (online or offline). With BountyRewardMinted the coins are new. False and no change
	 * when it can't (the infamy subsystem then keeps the amount owed and retries).
	 */
	virtual bool GiveCoins(const FDAPlayerKey& Player, int64 Amount, EDABountyCoinReason Reason) = 0;
};
