// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Infamy/DAPrisonSite.h"

#include "Components/SphereComponent.h"
#include "Infamy/DAInfamySubsystem.h"

ADAPrisonSite::ADAPrisonSite()
{
	PrimaryActorTick.bCanEverTick = false;
	Bounds = CreateDefaultSubobject<USphereComponent>(TEXT("Bounds"));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetSphereRadius(Radius);
	Bounds->SetHiddenInGame(true);
	RootComponent = Bounds;
}

void ADAPrisonSite::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (Bounds)
	{
		Bounds->SetSphereRadius(Radius);
	}
}

void ADAPrisonSite::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority())
	{
		if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
		{
			Infamy->RegisterPrisonSite(MakeInfo());
		}
	}
}

void ADAPrisonSite::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (HasAuthority())
	{
		if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
		{
			Infamy->UnregisterPrisonSite(MakeInfo().Id);
		}
	}
	Super::EndPlay(EndPlayReason);
}

FDAPrisonSiteInfo ADAPrisonSite::MakeInfo() const
{
	FDAPrisonSiteInfo Info;
	Info.Id = SiteId.IsNone() ? GetFName() : SiteId;
	Info.Land = Land;
	Info.Region = Region;
	Info.Location = GetActorLocation();
	Info.Radius = Radius;
	Info.bHoldsJail = bHoldsJail;
	Info.bHoldsPrison = bHoldsPrison;
	Info.bCapital = bCapital;
	Info.Capacity = FMath::Max(1, Capacity);
	Info.Security = Security;
	Info.Activities = Activities;
	Info.GearPolicy = GearPolicy;
	return Info;
}
