// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "VillageHealth/DAVillageHealthState.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Net/UnrealNetwork.h"

ADAVillageHealthState::ADAVillageHealthState()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	// Server passes run every few seconds; once a second is plenty to carry them.
	SetNetUpdateFrequency(1.f);
}

void ADAVillageHealthState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADAVillageHealthState, Villages);
}

void ADAVillageHealthState::SetVillages(const TArray<FDAVillageHealth>& NewVillages)
{
	if (!HasAuthority())
	{
		return;
	}
	TMap<FName, const FDAVillageHealth*> ByRegion;
	for (const FDAVillageHealth& Village : NewVillages)
	{
		ByRegion.Add(Village.Region, &Village);
	}

	bool bRemoved = false;
	for (int32 Index = Villages.Entries.Num() - 1; Index >= 0; --Index)
	{
		FDAVillageHealthEntry& Entry = Villages.Entries[Index];
		const FDAVillageHealth** Found = ByRegion.Find(Entry.Health.Region);
		if (!Found)
		{
			Villages.Entries.RemoveAtSwap(Index);
			bRemoved = true;
			continue;
		}
		if (Entry.Health != **Found)
		{
			Entry.Health = **Found;
			Villages.MarkItemDirty(Entry);
		}
		ByRegion.Remove(Entry.Health.Region);
	}
	for (const FDAVillageHealth& Village : NewVillages)
	{
		if (ByRegion.Contains(Village.Region))
		{
			FDAVillageHealthEntry& Added = Villages.Entries.AddDefaulted_GetRef();
			Added.Health = Village;
			Villages.MarkItemDirty(Added);
		}
	}
	if (bRemoved)
	{
		Villages.MarkArrayDirty();
	}
}

void ADAVillageHealthState::GetVillages(TArray<FDAVillageHealth>& OutVillages) const
{
	OutVillages.Reset(Villages.Entries.Num());
	for (const FDAVillageHealthEntry& Entry : Villages.Entries)
	{
		OutVillages.Add(Entry.Health);
	}
}

ADAVillageHealthState* ADAVillageHealthState::Find(const UWorld* World)
{
	if (!World)
	{
		return nullptr;
	}
	for (TActorIterator<ADAVillageHealthState> It(World); It; ++It)
	{
		return *It;
	}
	return nullptr;
}
