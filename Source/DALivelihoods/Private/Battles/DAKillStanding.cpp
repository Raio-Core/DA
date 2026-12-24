// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Battles/DAKillStanding.h"

float FDACrimeStandingRules::ForCrime(const FDACrimeStandingRules& Rules, FName Jurisdiction, int32 Severity, bool bInTown)
{
	if (!Rules.bEnabled || Jurisdiction.IsNone() || Severity <= 0)
	{
		return 0.f;
	}
	const float Loss = static_cast<float>(Severity) * FMath::Max(0.f, Rules.LossPerSeverity) * (bInTown ? FMath::Max(1.f, Rules.TownMultiplier) : 1.f);
	return -FMath::Min(Loss, FMath::Max(0.f, Rules.MaxLossPerCrime));
}

float FDACrimeStandingRules::ForServedSentence(const FDACrimeStandingRules& Rules, FName Land, int32 Severity)
{
	if (!Rules.bEnabled || Land.IsNone() || Severity <= 0)
	{
		return 0.f;
	}
	return static_cast<float>(Severity) * FMath::Max(0.f, Rules.ServedGainPerSeverity);
}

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
