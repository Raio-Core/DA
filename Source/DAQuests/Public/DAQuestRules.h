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
};
