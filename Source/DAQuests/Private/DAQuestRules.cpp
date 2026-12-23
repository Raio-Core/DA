// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAQuestRules.h"

const TArray<FName>& FDAQuestRules::GetHostiles(FName Region) const
{
	if (const FDAQuestHostiles* Found = RegionHostiles.Find(Region); Found && !Found->EnemyIds.IsEmpty())
	{
		return Found->EnemyIds;
	}
	return DefaultHostiles;
}

bool FDAQuestLogic::IsExpired(const FDAQuest& Quest, double SimNow)
{
	return SimNow >= Quest.ExpiresSimTime;
}

bool FDAQuestLogic::ApplyKill(FDAQuest& Quest, FName EnemyId, FName EnemyRegion, const FDAQuestRules& Rules)
{
	if (Quest.Status != EDAQuestStatus::Active || Quest.Kind != EDAQuestKind::Hunt || Quest.Progress >= Quest.KillsRequired)
	{
		return false;
	}
	if (!Quest.TargetEnemyIds.Contains(EnemyId))
	{
		return false;
	}
	if (Rules.bHuntRequiresRegionMatch && EnemyRegion != Quest.Region)
	{
		return false;
	}
	++Quest.Progress;
	if (Quest.Progress >= Quest.KillsRequired)
	{
		Quest.Status = EDAQuestStatus::ReadyToTurnIn;
	}
	return true;
}

int64 FDAQuestLogic::DeliverReward(const FDAQuestRules& Rules, int32 Count, float NeedLevel)
{
	const float Emptiness = 1.f - FMath::Clamp(NeedLevel, 0.f, 1.f);
	const double Base = static_cast<double>(FMath::Max(0, Count)) * Rules.RewardPerDeliveredItem;
	const double Reward = Base * (1.0 + Rules.UrgencyBonus * Emptiness);
	return FMath::Clamp<int64>(FMath::CeilToInt64(Reward), 0, Rules.MaxRewardCoins);
}

int32 FDAQuestLogic::HuntKills(const FDAQuestRules& Rules, float Severity)
{
	const int32 Min = FMath::Max(1, Rules.MinKills);
	const int32 Max = FMath::Max(Min, Rules.MaxKills);
	return FMath::Clamp(FMath::RoundToInt(static_cast<float>(Min) + FMath::Max(0.f, Severity) - 1.f), Min, Max);
}

int64 FDAQuestLogic::HuntReward(const FDAQuestRules& Rules, int32 Kills)
{
	return FMath::Clamp<int64>(static_cast<int64>(FMath::Max(0, Kills)) * Rules.RewardPerKill, 0, Rules.MaxRewardCoins);
}

int64 FDAQuestLogic::WorkReward(const FDAQuestRules& Rules, int32 Count, int64 UnitPrice)
{
	const int64 Base = static_cast<int64>(FMath::Max(0, Count)) * FMath::Max<int64>(0, UnitPrice);
	const int64 WithPremium = Base * (100 + FMath::Max(0, Rules.WorkPremiumPercent)) / 100;
	return FMath::Min<int64>(WithPremium, FMath::Max(0, Rules.MaxRewardCoins));
}

int64 FDAQuestLogic::EscortReward(const FDAQuestRules& Rules, float DistanceCm, bool bRefuge, FName DestinationRegion)
{
	const int64 Hundreds = static_cast<int64>(FMath::Max(0.f, DistanceCm) / 10000.f);
	int64 Reward = FMath::Max(0, Rules.EscortRewardBase) + Hundreds * FMath::Max(0, Rules.EscortRewardPer100m);
	if (bRefuge)
	{
		Reward += Reward * FMath::Max(0, Rules.RefugeBonusPercent) / 100;
	}
	double Multiplier = FMath::Max(0.f, bRefuge ? Rules.RefugePayoutMultiplier : Rules.VisitPayoutMultiplier);
	if (const float* ByRegion = Rules.DestinationPayoutMultipliers.Find(DestinationRegion))
	{
		Multiplier *= FMath::Max(0.f, *ByRegion);
	}
	const double Cap = FMath::Max(0, Rules.MaxRewardCoins);
	return FMath::RoundToInt64(FMath::Clamp(static_cast<double>(Reward) * Multiplier, 0.0, Cap));
}

int64 FDAQuestLogic::EscortAbandonPenalty(const FDAQuestRules& Rules, const FDAQuest& Quest)
{
	if (Quest.Kind != EDAQuestKind::Escort || Quest.Status != EDAQuestStatus::Active || Rules.EscortAbandonPenaltyPercent <= 0
		|| (Rules.bPenaltyOnlyAfterSettingOff && !Quest.bEscortSetOff))
	{
		return 0;
	}
	return FMath::CeilToInt64(static_cast<double>(FMath::Max<int64>(0, Quest.RewardCoins)) * Rules.EscortAbandonPenaltyPercent / 100.0);
}
