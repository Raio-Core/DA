// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Territory/DATerritoryTax.h"
#include "Guilds/DAGuildRoster.h"
#include "Territory/DATerritoryMap.h"

int64 FDATaxRules::GetDue(int64 Purse) const
{
	if (!bTaxes || Purse <= 0 || !(TaxPercent > 0.0))
	{
		return 0;
	}
	const int64 Share = FMath::FloorToInt64(static_cast<double>(Purse) * FMath::Min(TaxPercent, 100.0) / 100.0);
	return FMath::Clamp<int64>(Share, 0, FMath::Max<int64>(0, Purse - FMath::Max<int64>(0, LeftForTown)));
}

int64 FDATerritoryTax::Collect(IDATaxSource& Source, const FDATerritoryMap& Map, FDAGuildRoster& Roster, const FDATaxRules& Rules,
	TArray<FDATerritoryEvent>* OutEvents)
{
	int64 Total = 0;
	TSet<FName> Paid;
	for (const TPair<FName, FDATerritoryState>& Pair : Map.Territories)
	{
		const FDAGuildId Owner = Pair.Value.Owner;
		if (!Owner.IsValid() || !Roster.FindGuild(Owner) || (Rules.bPauseDuringSiege && Map.FindActiveSiegeAt(Pair.Key)))
		{
			continue;
		}
		TArray<FName> Towns;
		Source.GetTowns(Pair.Key, Towns);
		int64 FromRegion = 0;
		for (const FName Town : Towns)
		{
			bool bAlready = false;
			Paid.Add(Town, &bAlready);
			const int64 Due = bAlready ? 0 : Rules.GetDue(Source.GetCoins(Town));
			if (Due <= 0 || !Source.Take(Town, Due))
			{
				continue;
			}
			if (Roster.AddToTreasury(Owner, Due) != EDAGuildResult::Ok)
			{
				Source.GiveBack(Town, Due);
				continue;
			}
			FromRegion += Due;
		}
		if (FromRegion > 0 && OutEvents)
		{
			FDATerritoryEvent& Event = OutEvents->AddDefaulted_GetRef();
			Event.Type = EDATerritoryEventType::TaxCollected;
			Event.TerritoryId = Pair.Key;
			Event.Guild = Owner;
			Event.Coins = FromRegion;
		}
		Total += FromRegion;
	}
	return Total;
}
