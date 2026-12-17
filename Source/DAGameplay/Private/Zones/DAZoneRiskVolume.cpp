// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Zones/DAZoneRiskVolume.h"
#include "Components/BrushComponent.h"
#include "Zones/DAZoneRiskSubsystem.h"

ADAZoneRiskVolume::ADAZoneRiskVolume(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	if (UBrushComponent* Brush = GetBrushComponent())
	{
		// Query-only with every channel ignored: the brush keeps a physics shape so EncompassesPoint works,
		// but it never blocks, overlaps or fires events.
		Brush->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		Brush->SetCollisionResponseToAllChannels(ECR_Ignore);
		Brush->SetGenerateOverlapEvents(false);
		Brush->SetCanEverAffectNavigation(false);
	}
	// Level geometry: exists on server and clients from the map, never needs to replicate.
	bReplicates = false;
}

void ADAZoneRiskVolume::BeginPlay()
{
	Super::BeginPlay();
	if (UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this))
	{
		Zones->RegisterVolume(this);
	}
}

void ADAZoneRiskVolume::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (UDAZoneRiskSubsystem* Zones = UDAZoneRiskSubsystem::Get(this))
	{
		Zones->UnregisterVolume(this);
	}
	Super::EndPlay(EndPlayReason);
}

FDAZoneRiskInfo ADAZoneRiskVolume::GetZoneInfo() const
{
	FDAZoneRiskInfo Info;
	Info.bIsDefault = false;
	if (Profile)
	{
		Info.Tier = Profile->Tier;
		Info.Rules = Profile->Rules;
		Info.DisplayName = Profile->DisplayName;
	}
	else
	{
		Info.Tier = Tier;
		Info.Rules = FDADeathDropRules::MakeDefault(Tier);
	}
	if (!ZoneName.IsEmpty())
	{
		Info.DisplayName = ZoneName;
	}
	return Info;
}
