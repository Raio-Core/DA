// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Territory/DASiegeObjective.h"
#include "Components/SceneComponent.h"
#include "Guilds/DAGuildSubsystem.h"
#include "Net/UnrealNetwork.h"
#include "Territory/DATerritoryVolume.h"

ADASiegeObjective::ADASiegeObjective(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	PrimaryActorTick.bCanEverTick = false;
	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
	bReplicates = true;
	bAlwaysRelevant = true;
	SetNetUpdateFrequency(2.f);
	SetMinNetUpdateFrequency(0.5f);
}

void ADASiegeObjective::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		if (UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
		{
			Guilds->RegisterSiegeObjective(this);
		}
	}
}

void ADASiegeObjective::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (UDAGuildSubsystem* Guilds = UDAGuildSubsystem::Get(this))
		{
			Guilds->UnregisterSiegeObjective(this);
		}
	}
	Super::EndPlay(EndPlayReason);
}

void ADASiegeObjective::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);
	DOREPLIFETIME(ADASiegeObjective, bSiegeActive);
	DOREPLIFETIME(ADASiegeObjective, Progress);
	DOREPLIFETIME(ADASiegeObjective, Holder);
}

FName ADASiegeObjective::GetTerritoryId() const
{
	return Territory ? Territory->GetTerritoryId() : NAME_None;
}

bool ADASiegeObjective::IsWithinRadius(const FVector& Location) const
{
	return FVector::DistSquared(GetActorLocation(), Location) <= FMath::Square(static_cast<double>(Radius));
}

void ADASiegeObjective::SetServerState(bool bActive, float NewProgress, EDASiegeSide NewHolder)
{
	if (!HasAuthority())
	{
		return;
	}
	// Whole percents only: enough for a capture bar, and a 120 s capture changes it less than once a second.
	const float Rounded = FMath::RoundToFloat(FMath::Clamp(NewProgress, 0.f, 1.f) * 100.f) / 100.f;
	if (bSiegeActive == bActive && Progress == Rounded && Holder == NewHolder)
	{
		return;
	}
	bSiegeActive = bActive;
	Progress = Rounded;
	Holder = NewHolder;
	OnObjectiveChanged.Broadcast(this);
}

void ADASiegeObjective::OnRep_State()
{
	OnObjectiveChanged.Broadcast(this);
}
