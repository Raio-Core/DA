// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Zones/DAZoneRiskVolume.h"
#include "Components/BrushComponent.h"
#include "Zones/DAZoneRiskSubsystem.h"

ADAZoneRiskVolume::ADAZoneRiskVolume(const FObjectInitializer& ObjectInitializer)
	: Super(ObjectInitializer)
{
	if (UBrushComponent* BrushComp = GetBrushComponent())
	{
		// Query-only with every channel ignored: the brush keeps a physics shape so EncompassesPoint works,
		// but it never blocks, overlaps or fires events.
		BrushComp->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
		BrushComp->SetCollisionResponseToAllChannels(ECR_Ignore);
		BrushComp->SetGenerateOverlapEvents(false);
		BrushComp->SetCanEverAffectNavigation(false);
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

bool ADAZoneRiskVolume::ContainsPoint(FVector Point, float SphereRadius, float* OutDistanceToPoint) const
{
	if (GetBrushComponent() && GetBrushComponent()->Brush)
	{
		return EncompassesPoint(Point, SphereRadius, OutDistanceToPoint);
	}
	if (!FallbackBoxHalfExtents.IsNearlyZero())
	{
		const FBox Box = FBox::BuildAABB(GetActorLocation(), FallbackBoxHalfExtents + FVector(SphereRadius));
		if (OutDistanceToPoint)
		{
			*OutDistanceToPoint = FMath::Sqrt(Box.ComputeSquaredDistanceToPoint(Point));
		}
		return Box.IsInsideOrOn(Point);
	}
	return EncompassesPoint(Point, SphereRadius, OutDistanceToPoint);
}

FBox ADAZoneRiskVolume::GetZoneBounds() const
{
	if (GetBrushComponent() && GetBrushComponent()->Brush)
	{
		const FBox BrushBounds = GetComponentsBoundingBox(true);
		if (BrushBounds.IsValid)
		{
			return BrushBounds;
		}
	}
	if (!FallbackBoxHalfExtents.IsNearlyZero())
	{
		return FBox::BuildAABB(GetActorLocation(), FallbackBoxHalfExtents);
	}
	return FBox(ForceInit);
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
