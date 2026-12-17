// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Territory/DATerritoryVolume.h"
#include "Components/BrushComponent.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Net/UnrealNetwork.h"

ADATerritoryVolume::ADATerritoryVolume(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	if (UBrushComponent* Brush = GetBrushComponent())
	{
		// Query-only with every channel ignored: EncompassesPoint works, nothing blocks, overlaps or fires events.
		Brush->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Brush->SetCollisionResponseToAllChannels(ECR_Ignore);
		Brush->SetGenerateOverlapEvents(false);
		Brush->SetCanEverAffectNavigation(false);
	}
	// Placed in the map, so it exists everywhere already; it replicates only the small public status.
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(1.f);
	SetMinNetUpdateFrequency(0.2f);
}

void ADATerritoryVolume::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		if (UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
		{
			Guilds->RegisterTerritoryVolume(this);
		}
	}
}

void ADATerritoryVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
		{
			Guilds->UnregisterTerritoryVolume(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ADATerritoryVolume::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADATerritoryVolume, OwnerGuildId);
	DOREPLIFETIME(ADATerritoryVolume, OwnerGuildTag);
	DOREPLIFETIME(ADATerritoryVolume, SiegeWindowHourOfWeek);
	DOREPLIFETIME(ADATerritoryVolume, bHasOpenSiege);
	DOREPLIFETIME(ADATerritoryVolume, SiegePhase);
	DOREPLIFETIME(ADATerritoryVolume, SiegeStartsAt);
	DOREPLIFETIME(ADATerritoryVolume, SiegeEndsAt);
	DOREPLIFETIME(ADATerritoryVolume, AttackerGuildTag);
}

FName ADATerritoryVolume::GetTerritoryId() const
{
	return Definition ? Definition->Data.TerritoryId : NAME_None;
}

void ADATerritoryVolume::SetServerStatus(const FDAGuildId& Owner, const FString& OwnerTag, int32 WindowHourOfWeek, const FDASiege* Siege,
	const FString& AttackerTag)
{
	if (!HasAuthority())
	{
		return;
	}
	const bool bOpen = Siege && Siege->IsOpen();
	const EDASiegePhase NewPhase = Siege ? Siege->Phase : EDASiegePhase::Scheduled;
	const int64 NewStarts = bOpen ? Siege->StartsAt : 0;
	const int64 NewEnds = bOpen ? Siege->EndsAt : 0;
	const FString NewAttackerTag = bOpen ? AttackerTag : FString();
	if (OwnerGuildId == Owner.Value && OwnerGuildTag == OwnerTag && SiegeWindowHourOfWeek == WindowHourOfWeek && bHasOpenSiege == bOpen
		&& SiegePhase == NewPhase && SiegeStartsAt == NewStarts && SiegeEndsAt == NewEnds && AttackerGuildTag == NewAttackerTag)
	{
		return;
	}
	OwnerGuildId = Owner.Value;
	OwnerGuildTag = OwnerTag;
	SiegeWindowHourOfWeek = WindowHourOfWeek;
	bHasOpenSiege = bOpen;
	SiegePhase = NewPhase;
	SiegeStartsAt = NewStarts;
	SiegeEndsAt = NewEnds;
	AttackerGuildTag = NewAttackerTag;
	ForceNetUpdate();
	// The server gets no OnRep.
	OnStatusChanged.Broadcast(this);
}

void ADATerritoryVolume::OnRep_Status()
{
	OnStatusChanged.Broadcast(this);
}
