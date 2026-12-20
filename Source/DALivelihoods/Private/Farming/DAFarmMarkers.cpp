// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Farming/DAFarmMarkers.h"
#include "Components/BoxComponent.h"
#include "Farming/DAFarmSubsystem.h"
#include "Settlements/DASettlement.h"

ADAFarmSiteMarker::ADAFarmSiteMarker()
{
	PrimaryActorTick.bCanEverTick = false;
	bReplicates = false;

	Area = CreateDefaultSubobject<UBoxComponent>(TEXT("Area"));
	Area->SetBoxExtent(FVector(400.f, 400.f, 50.f));
	Area->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Area->SetCanEverAffectNavigation(false);
	RootComponent = Area;
}

FName ADAFarmSiteMarker::GetSiteKey() const
{
	return SiteGuid.IsValid() ? FName(*(TEXT("Farm_") + SiteGuid.ToString(EGuidFormats::Digits))) : NAME_None;
}

FName ADAFarmSiteMarker::ResolveRegion() const
{
	if (!Region.IsNone())
	{
		return Region;
	}
	const ADASettlement* Settlement = ADASettlement::FindNearest(this, GetActorLocation());
	return Settlement ? Settlement->GetRegion() : NAME_None;
}

void ADAFarmSiteMarker::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	if (!SiteGuid.IsValid())
	{
		SiteGuid = FGuid::NewGuid();
	}
}

#if WITH_EDITOR
void ADAFarmSiteMarker::PostDuplicate(EDuplicateMode::Type DuplicateMode)
{
	Super::PostDuplicate(DuplicateMode);
	// A copy pasted in the editor is a new site; a PIE copy of the level is the same site.
	if (DuplicateMode == EDuplicateMode::Normal)
	{
		SiteGuid = FGuid::NewGuid();
	}
}
#endif

void ADAFarmSiteMarker::BeginPlay()
{
	Super::BeginPlay();
	if (HasAuthority() && !GetSiteKey().IsNone())
	{
		RegisterSite();
	}
}

void ADAFarmSiteMarker::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	// The site's state stays in the farm simulation (and the save) when the marker unloads: crops keep growing.
	Super::EndPlay(EndPlayReason);
}

ADAFarmPlotMarker::ADAFarmPlotMarker()
{
	Area->SetBoxExtent(FVector(800.f, 400.f, 50.f));
}

void ADAFarmPlotMarker::RegisterSite()
{
	UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this);
	if (!Farms)
	{
		return;
	}
	FDAFarmPlot Plot;
	Plot.Key = GetSiteKey();
	Plot.Ownership = Ownership;
	Plot.Region = ResolveRegion();
	Plot.Location = GetActorLocation();
	Plot.CropId = CropId;
	if (bStartSown)
	{
		// Only used if the world has no saved state for this plot yet.
		Plot.State = EDACropState::Growing;
		Plot.Growth = 0.25f;
		Plot.Care = 1.f;
	}
	Farms->RegisterPlot(Plot);
}

ADAAnimalPenMarker::ADAAnimalPenMarker()
{
	Ownership = EDAFarmOwnership::Household;
	StartingStock = {FDAPenStock()};
}

void ADAAnimalPenMarker::RegisterSite()
{
	UDAFarmSubsystem* Farms = UDAFarmSubsystem::Get(this);
	if (!Farms)
	{
		return;
	}
	FDAAnimalPen Pen;
	Pen.Key = GetSiteKey();
	Pen.Ownership = Ownership;
	Pen.Region = ResolveRegion();
	Pen.Location = GetActorLocation();
	Pen.Capacity = Capacity;
	for (const FDAPenStock& Stock : StartingStock)
	{
		const FDAAnimalSpec* Spec = Farms->GetRules().FindAnimal(Stock.Kind);
		for (int32 i = 0; Spec && i < Stock.Count; ++i)
		{
			FDAFarmAnimal& Animal = Pen.Animals.AddDefaulted_GetRef();
			Animal.Kind = Stock.Kind;
			Animal.AgeSimHours = Stock.bStartGrown ? Spec->MatureSimHours : 0.f;
		}
	}
	Pen.Feed = StartingFeedPerAnimal * Pen.Animals.Num();
	Farms->RegisterPen(Pen);
}
