// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Season/DASeasonState.h"
#include "Net/UnrealNetwork.h"
#include "Season/DASeasonSubsystem.h"

ADASeasonState::ADASeasonState()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = true;
	bAlwaysRelevant = true;
	// The season changes a few times a year; a slow update rate is plenty, and SetSnapshot forces an update.
	SetNetUpdateFrequency(0.2f);
}

void ADASeasonState::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADASeasonState, Snapshot);
}

void ADASeasonState::BeginPlay()
{
	Super::BeginPlay();
	if (UDASeasonSubsystem* Seasons = UDASeasonSubsystem::Get(this))
	{
		Seasons->RegisterState(this);
	}
}

void ADASeasonState::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDASeasonSubsystem* Seasons = UDASeasonSubsystem::Get(this))
	{
		Seasons->UnregisterState(this);
	}
	Super::EndPlay(EndPlayReason);
}

void ADASeasonState::SetSnapshot(const FDASeasonSnapshot& NewSnapshot)
{
	if (!HasAuthority())
	{
		return;
	}
	Snapshot = NewSnapshot;
	ForceNetUpdate();
}

void ADASeasonState::OnRep_Snapshot()
{
	if (UDASeasonSubsystem* Seasons = UDASeasonSubsystem::Get(this))
	{
		Seasons->HandleReplicatedSnapshot(Snapshot);
	}
}
