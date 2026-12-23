// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAQuestTypes.h"
#include "DAQuestRules.generated.h"

/** A list of enemy IDs, because a TMap value cannot be a bare array property. */
USTRUCT(BlueprintType)
struct DAQUESTS_API FDAQuestHostiles
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunt")
	TArray<FName> EnemyIds;
};

/** Tuning for quest generation and rewards. Set in Project Settings > Game > DarkAge Quests. */
USTRUCT(BlueprintType)
struct DAQUESTS_API FDAQuestRules
{
	GENERATED_BODY()

	// ---- Board ----

	/** Offers kept on one region's board at a time. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board", meta = (ClampMin = "0", UIMax = "20"))
	int32 MaxOffersPerRegion = 6;

	/** Sim hours an offer stays up. 48 sim hours is 12 real hours at 4:1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board", meta = (ClampMin = "1.0"))
	float OfferLifetimeSimHours = 48.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Board", meta = (ClampMin = "1", UIMax = "20"))
	int32 MaxActiveQuestsPerPlayer = 5;

	// ---- Deliver (from Hunger) ----

	/** A need counts as pressing below this level. Matches the archetype's own ActBelow when that is lower. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deliver", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float HungerQuestBelow = 0.5f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deliver", meta = (ClampMin = "1"))
	int32 MaxDeliverCount = 5;

	/** Coin per item delivered, before the urgency bonus. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deliver", meta = (ClampMin = "0"))
	int32 RewardPerDeliveredItem = 15;

	/** Extra reward, as a share of the base, for a completely empty need. Scales with how empty it is. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Deliver", meta = (ClampMin = "0.0", ClampMax = "4.0"))
	float UrgencyBonus = 1.f;

	// ---- Work orders (the job board: producers short of an input) ----

	/** Working NPCs who are out of an input post supply orders. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work")
	bool bWorkOrders = true;

	/** An order asks for enough for this many crafts of the recipe the NPC is stuck on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work", meta = (ClampMin = "1", UIMax = "10"))
	int32 WorkOrderBatches = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work", meta = (ClampMin = "1"))
	int32 MaxWorkOrderCount = 12;

	/** Price per unit when the NPC's archetype does not trade the item. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work", meta = (ClampMin = "1"))
	int32 WorkDefaultUnitPrice = 5;

	/** What an NPC pays over its own price for the item to be brought to the door. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work", meta = (ClampMin = "0", UIMax = "200", Units = "Percent"))
	int32 WorkPremiumPercent = 25;

	/** How pressing a work order is, against hunger (1..2) and safety/grievance (0..2). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Work", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float WorkPriority = 0.6f;

	// ---- Hunt (from Safety and grievances) ----

	/** An NPC whose Safety is below this asks for the neighbourhood to be cleared. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunt", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float SafetyQuestBelow = 0.5f;

	/** A robbery, assault or killing counts as a grievance only if the NPC is this sure of it. Rumour is often less sure. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunt", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GrievanceMinConfidence = 0.3f;

	/** ... and it still matters to them this much. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunt", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float GrievanceMinSalience = 0.25f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunt", meta = (ClampMin = "1"))
	int32 MinKills = 2;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunt", meta = (ClampMin = "1"))
	int32 MaxKills = 8;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunt", meta = (ClampMin = "0"))
	int32 RewardPerKill = 25;

	/** Enemy IDs a region's hunt quests ask for. A region not listed uses DefaultHostiles. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunt")
	TMap<FName, FDAQuestHostiles> RegionHostiles;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunt")
	TArray<FName> DefaultHostiles = { TEXT("Enemy_Bandit"), TEXT("Enemy_Wolf"), TEXT("Enemy_Skeleton"), TEXT("Enemy_Brute") };

	/** If true a kill counts only when the enemy's spawn region is the quest's region. Off until spawn regions and NPC regions share names. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Hunt")
	bool bHuntRequiresRegionMatch = false;

	// ---- Escort (from kin elsewhere, and from fear) ----

	/** NPCs ask to be walked to people in other regions. Off takes open offers down; escorts already accepted can still be finished. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort")
	bool bEscorts = true;

	/**
	 * An NPC with no living kin in another region may ask to visit someone of their own faction there instead. Settlements
	 * found their people without family links, so with this off nobody asks until something creates kin across regions.
	 * Fleeing for good (Refuge) always needs real kin.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (EditCondition = "bEscorts"))
	bool bVisitsWithoutKin = true;

	/** A trip shorter than this (straight line, home to the kin's door) is not worth an escort. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0", Units = "cm"))
	float MinEscortDistanceCm = 3000.f;

	/** Nobody asks to be walked further than this. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0", Units = "cm"))
	float MaxEscortDistanceCm = 300000.f;

	/** Chance per sim day that an NPC with kin elsewhere wants to visit them. Rolled from the world's state, not at random. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float KinVisitChancePerDay = 0.1f;

	/** An NPC whose Safety is below this flees to kin for good (Refuge) rather than asking for hostiles to be culled. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RefugeSafetyBelow = 0.2f;

	/** How pressing a visit is, against hunger (1..2), safety/grievance (0..2) and work orders. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0.0", UIMax = "2.0"))
	float KinVisitPriority = 0.4f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0"))
	int32 EscortRewardBase = 20;

	/** Extra coin per 100 m of straight-line distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0"))
	int32 EscortRewardPer100m = 3;

	/** Someone fleeing pays this much more: it matters more to them. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0", UIMax = "200", Units = "Percent"))
	int32 RefugeBonusPercent = 50;

	/** Multiplies the reward of a visit (Kin). Applied when the offer is made, because the NPC sets the coin aside at accept. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort|Payout", meta = (ClampMin = "0.0", UIMax = "5.0"))
	float VisitPayoutMultiplier = 1.f;

	/** Multiplies the reward of someone fleeing for good (Refuge), on top of RefugeBonusPercent. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort|Payout", meta = (ClampMin = "0.0", UIMax = "5.0"))
	float RefugePayoutMultiplier = 1.f;

	/** Extra multiplier by destination region ID, for roads that deserve better pay. A region not listed uses 1. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort|Payout")
	TMap<FName, float> DestinationPayoutMultipliers;

	/**
	 * Giving up an escort costs the player this share of its reward, paid to the NPC they left (never more than the player
	 * carries). 0 = free. An escort that ends any other way costs nothing.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort|Penalty", meta = (ClampMin = "0", UIMax = "100", Units = "Percent"))
	int32 EscortAbandonPenaltyPercent = 10;

	/** The penalty only counts once the NPC has set off with the player. Off: it counts from the moment the work is taken. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort|Penalty")
	bool bPenaltyOnlyAfterSettingOff = true;

	/** An escort on the road never runs out of time and does not end if the person they are going to dies meanwhile. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort")
	bool bUnderwayNeverExpires = true;

	/** A visitor stands at the door this long (real seconds) after arriving, before their body goes back to its errands. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0.0", Units = "s"))
	float VisitStaySeconds = 60.f;

	/** Someone who fled arrives feeling at least this safe: they are with family now. Stops them asking to flee again at once. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0.0", ClampMax = "1.0"))
	float RefugeArrivalSafety = 0.6f;

	/** Real seconds between escort steps on the server (following, waiting, arriving). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0.05", UIMax = "1.0", Units = "s"))
	float EscortStepSeconds = 0.25f;

	/** The escort starts when the player talks to the NPC within this distance. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "0", Units = "cm"))
	float EscortStartRadiusCm = 800.f;

	/** The NPC walks until it is this close behind the player. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "50", Units = "cm"))
	float EscortFollowDistanceCm = 300.f;

	/** Further behind than this and the NPC hurries (EscortHurrySpeed instead of EscortWalkSpeed). */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "50", Units = "cm"))
	float EscortHurryDistanceCm = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "50", Units = "cm/s"))
	float EscortWalkSpeed = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "50", Units = "cm/s"))
	float EscortHurrySpeed = 550.f;

	/** The NPC follows the player's own path: a point every this many cm. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "25", Units = "cm"))
	float EscortTrailSpacingCm = 150.f;

	/** If the player gets further away than this, the NPC stops and waits. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "100", Units = "cm"))
	float EscortLeashCm = 3000.f;

	/** ... and after waiting this long (real seconds), gives up and stops following. The quest stays; talk to them to go on. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "1", Units = "s"))
	float EscortGiveUpSeconds = 60.f;

	/** Arrived when the NPC is this close (2D) to the destination. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Escort", meta = (ClampMin = "50", Units = "cm"))
	float EscortArriveRadiusCm = 700.f;

	// ---- Rewards ----

	/** No quest pays more than this, whatever the formula says. Quest coin is created from nothing, so keep it small. */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Rewards", meta = (ClampMin = "0"))
	int32 MaxRewardCoins = 500;

	const TArray<FName>& GetHostiles(FName Region) const;
};

/** The rules of progress, expiry and reward as pure functions over a quest, so they are testable without a world. */
struct DAQUESTS_API FDAQuestLogic
{
	/** True once SimNow has passed the quest's expiry. */
	static bool IsExpired(const FDAQuest& Quest, double SimNow);

	/**
	 * Counts a kill towards an Active Hunt quest. Returns true if progress changed. Reaching KillsRequired makes the
	 * quest ReadyToTurnIn; progress never goes past KillsRequired.
	 */
	static bool ApplyKill(FDAQuest& Quest, FName EnemyId, FName EnemyRegion, const FDAQuestRules& Rules);

	/** Reward for delivering Count items to an NPC whose need is at NeedLevel (0 empty .. 1 full). Capped by MaxRewardCoins. */
	static int64 DeliverReward(const FDAQuestRules& Rules, int32 Count, float NeedLevel);

	/** Kills asked for by a grievance of Severity (1 is ordinary), within MinKills..MaxKills. */
	static int32 HuntKills(const FDAQuestRules& Rules, float Severity);

	/** Reward for Kills kills, capped by MaxRewardCoins. */
	static int64 HuntReward(const FDAQuestRules& Rules, int32 Kills);

	/** Reward for a supply order of Count units at UnitPrice, with the work premium, capped by MaxRewardCoins. */
	static int64 WorkReward(const FDAQuestRules& Rules, int32 Count, int64 UnitPrice);

	/**
	 * Reward for walking an NPC DistanceCm (straight line) to DestinationRegion, more if they are fleeing, times the payout
	 * multipliers. Capped by MaxRewardCoins.
	 */
	static int64 EscortReward(const FDAQuestRules& Rules, float DistanceCm, bool bRefuge, FName DestinationRegion = NAME_None);

	/** Coin a player owes the giver for abandoning Quest now, before looking at what they carry. 0 for anything but an unfinished escort. */
	static int64 EscortAbandonPenalty(const FDAQuestRules& Rules, const FDAQuest& Quest);
};
