// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Settlements/DASettlementLaw.h"
#include "DALivelihoodTime.h"
#include "DALivelihoods.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "Infamy/DAInfamySubsystem.h"
#include "Settlements/DASettlement.h"

// ---- Pure rules ----

bool FDASettlementLaw::IsMarketDay(const FDALawSite& Site, int64 WorldDay)
{
	if (Site.MarketDayInterval <= 0 || WorldDay < 0)
	{
		return false;
	}
	const int64 Interval = Site.MarketDayInterval;
	const int64 Offset = ((static_cast<int64>(Site.MarketDayOffset) % Interval) + Interval) % Interval;
	return WorldDay % Interval == Offset;
}

FDALawContext FDASettlementLaw::Resolve(TConstArrayView<FDALawSite> Sites, const FVector& Location, float JurisdictionRadius, int64 WorldDay)
{
	FDALawContext Law;
	const FDALawSite* NearestTown = nullptr;
	double NearestTownDistSq = TNumericLimits<double>::Max();
	const FDALawSite* NearestLand = nullptr;
	double NearestLandDistSq = TNumericLimits<double>::Max();
	const double JurisdictionSq = FMath::IsFinite(JurisdictionRadius) && JurisdictionRadius > 0.f
		? static_cast<double>(JurisdictionRadius) * JurisdictionRadius : 0.0;

	for (const FDALawSite& Site : Sites)
	{
		if (Site.Region.IsNone())
		{
			continue;
		}
		const double DistSq = FVector::DistSquared2D(Site.Centre, Location);
		const double TownSq = Site.TownRadius > 0.f ? static_cast<double>(Site.TownRadius) * Site.TownRadius : -1.0;
		if (DistSq <= TownSq && DistSq < NearestTownDistSq)
		{
			NearestTown = &Site;
			NearestTownDistSq = DistSq;
		}
		if (DistSq <= JurisdictionSq && DistSq < NearestLandDistSq)
		{
			NearestLand = &Site;
			NearestLandDistSq = DistSq;
		}
	}

	if (const FDALawSite* Holder = NearestTown ? NearestTown : NearestLand)
	{
		Law.Region = Holder->Region;
		Law.Jurisdiction = Holder->FactionId;
		Law.bInTown = NearestTown != nullptr;
		Law.bMarketDay = Law.bInTown && IsMarketDay(*Holder, WorldDay);
	}
	return Law;
}

// ---- Subsystem ----

bool UDASettlementLawSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

void UDASettlementLawSubsystem::OnWorldBeginPlay(UWorld& InWorld)
{
	Super::OnWorldBeginPlay(InWorld);
	UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this);
	if (!Infamy)
	{
		return;
	}
	TWeakObjectPtr<UDASettlementLawSubsystem> WeakThis(this);
	Infamy->SetLawLocationProvider([WeakThis](const FVector& Location)
	{
		const UDASettlementLawSubsystem* Self = WeakThis.Get();
		return Self ? Self->GetLawAt(Location) : FDALawContext();
	});
	bInstalled = true;
	UE_LOG(LogDALivelihoods, Log, TEXT("Settlement law: towns and regions now shape infamy (jurisdiction %.0f m)"), JurisdictionRadiusCm / 100.f);
}

void UDASettlementLawSubsystem::Deinitialize()
{
	if (bInstalled)
	{
		if (UDAInfamySubsystem* Infamy = UDAInfamySubsystem::Get(this))
		{
			Infamy->SetLawLocationProvider(nullptr);
		}
		bInstalled = false;
	}
	Super::Deinitialize();
}

FDALawContext UDASettlementLawSubsystem::GetLawAt(const FVector& Location) const
{
	UWorld* World = GetWorld();
	if (!World)
	{
		return FDALawContext();
	}
	// Settlements are few and deaths are rare, so the list is gathered on each question rather than kept in step.
	TArray<FDALawSite> Sites;
	for (TActorIterator<ADASettlement> It(World); It; ++It)
	{
		FDALawSite& Site = Sites.AddDefaulted_GetRef();
		Site.Region = It->GetRegion();
		Site.FactionId = It->GetFactionId();
		Site.Centre = It->GetActorLocation();
		Site.TownRadius = It->GetRadius();
		Site.MarketDayInterval = It->GetMarketDayInterval();
		Site.MarketDayOffset = It->GetMarketDayOffset();
	}
	const double WorldHours = DALivelihoodTime::GetWorldHours(this);
	const int64 WorldDay = FMath::IsFinite(WorldHours) && WorldHours > 0.0 ? static_cast<int64>(FMath::FloorToDouble(WorldHours / 24.0)) : 0;
	return FDASettlementLaw::Resolve(Sites, Location, JurisdictionRadiusCm, WorldDay);
}
