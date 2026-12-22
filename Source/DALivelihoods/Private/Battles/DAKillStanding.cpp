// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Battles/DAKillStanding.h"

void FDAKillStandingRules::Compute(const FDAKillStandingRules& Rules, FName OriginFaction, bool bRootrotTouched, int32 Level, bool bBoss, TMap<FName, float>& OutDeltas)
{
	OutDeltas.Reset();
	if (!Rules.bEnabled)
	{
		return;
	}
	const float Scale = static_cast<float>(FMath::Max(1, Level)) * (bBoss ? Rules.BossMultiplier : 1.f);
	auto Add = [&OutDeltas, &Rules](FName Faction, float Delta)
	{
		if (Faction.IsNone() || Delta <= 0.f)
		{
			return;
		}
		float& Total = OutDeltas.FindOrAdd(Faction);
		Total = FMath::Min(Total + Delta, Rules.MaxPerKill);
	};
	Add(OriginFaction, Rules.OriginStandingPerLevel * Scale);
	if (bRootrotTouched)
	{
		for (const TPair<FName, float>& Pair : Rules.RootrotStandingPerLevel)
		{
			Add(Pair.Key, Pair.Value * Scale);
		}
	}
}
