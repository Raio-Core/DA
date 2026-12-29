// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Shops/DAHaggleBook.h"

const FDAHaggleDeal* FDAHaggleBook::Find(const FDAPersonRef& Customer, FDANpcId Npc, double Now) const
{
	const FDAHaggleDeal* Deal = Deals.Find(TPair<FDAPersonRef, FDANpcId>(Customer, Npc));
	return Deal && Now < Deal->Until ? Deal : nullptr;
}

void FDAHaggleBook::Record(const FDAPersonRef& Customer, FDANpcId Npc, double Now, const FDADiceRollResult& Roll, const FDAWorldDiceRules& Rules)
{
	// Haggling is rare enough that this is the moment to drop what has run out.
	for (auto It = Deals.CreateIterator(); It; ++It)
	{
		if (It.Value().Until <= Now)
		{
			It.RemoveCurrent();
		}
	}

	FDAHaggleDeal Deal;
	Deal.IntelDepth = DepthFor(Roll);
	if (Deal.IntelDepth > 0)
	{
		Deal.Until = Now + Rules.BargainSeconds;
	}
	else
	{
		Deal.Until = Now + (Roll.bCriticalFailure ? Rules.HaggleInsultSeconds : Rules.HaggleRetrySeconds);
	}
	Deals.Add(TPair<FDAPersonRef, FDANpcId>(Customer, Npc), Deal);
}

int32 FDAHaggleBook::DepthFor(const FDADiceRollResult& Roll)
{
	if (!Roll.bSuccess || Roll.bCriticalFailure)
	{
		return 0;
	}
	if (Roll.bCriticalSuccess)
	{
		return 3;
	}
	const int32 Margin = FMath::Max(0, Roll.Total - Roll.DifficultyClass);
	return FMath::Clamp(1 + Margin / 5, 1, 3);
}
