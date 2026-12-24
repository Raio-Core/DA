// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Towns/DATownTaxSource.h"
#include "EngineUtils.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Settlements/DASettlement.h"
#include "Towns/DATownSubsystem.h"

FDATownTaxSource::FDATownTaxSource(UDATownSubsystem& InTowns)
	: Towns(&InTowns)
{
}

void FDATownTaxSource::GetTowns(FName TerritoryId, TArray<FName>& OutTowns) const
{
	OutTowns.Reset();
	const UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(Towns.Get());
	const FDATerritoryState* Territory = Guilds ? Guilds->GetTerritoryMap().FindTerritory(TerritoryId) : nullptr;
	if (!Territory)
	{
		return;
	}
	OutTowns = Territory->Definition.TaxedTowns;
	if (OutTowns.IsEmpty())
	{
		for (TActorIterator<ADASettlement> It(Towns->GetWorld()); It; ++It)
		{
			if (!It->GetRegion().IsNone() && Guilds->GetTerritoryIdAt(It->GetActorLocation()) == TerritoryId)
			{
				OutTowns.AddUnique(It->GetRegion());
			}
		}
	}
}

int64 FDATownTaxSource::GetCoins(FName Town) const
{
	return Towns.IsValid() ? Towns->GetTreasury().GetCoins(Town) : 0;
}

bool FDATownTaxSource::Take(FName Town, int64 Amount)
{
	return Towns.IsValid() && Towns->GetMutableTreasury().Withdraw(Town, Amount);
}

void FDATownTaxSource::GiveBack(FName Town, int64 Amount)
{
	if (Towns.IsValid())
	{
		Towns->GetMutableTreasury().Deposit(Town, Amount);
	}
}
