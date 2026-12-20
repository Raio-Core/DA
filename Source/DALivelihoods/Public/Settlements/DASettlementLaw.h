// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Infamy/DAInfamyTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DASettlementLaw.generated.h"

/** One settlement as the law sees it. Plain data, so the rules can be tested without a level. */
struct DALIVELIHOODS_API FDALawSite
{
	FName Region;
	FName FactionId;
	FVector Centre = FVector::ZeroVector;
	/** Inside this (flat distance) it is the town itself. */
	float TownRadius = 0.f;
	/** A market day every this many world days; 0 = no market day. */
	int32 MarketDayInterval = 0;
	/** Which day of the cycle is market day (0-based). */
	int32 MarketDayOffset = 0;
};

/** Pure rules: whose land a spot is, whether it is in a town, and whether that town is holding market. */
struct DALIVELIHOODS_API FDASettlementLaw
{
	/** True when WorldDay (whole world days since the world began) is Site's market day. */
	static bool IsMarketDay(const FDALawSite& Site, int64 WorldDay);

	/**
	 * The law at Location. Inside a town's radius it is that town (the nearest, if radii overlap), on its market day or
	 * not. Otherwise the nearest settlement within JurisdictionRadius (flat distance) gives the region and faction, and it
	 * is not a town. Further out it is no one's land: an empty context.
	 */
	static FDALawContext Resolve(TConstArrayView<FDALawSite> Sites, const FVector& Location, float JurisdictionRadius, int64 WorldDay);
};

/**
 * Gives the infamy rules their towns: at begin play on the server it installs UDAInfamySubsystem's law location query,
 * which answers from the placed ADASettlement actors (region, faction, town radius, market day) and the world clock.
 *
 * Config (DefaultGame.ini):
 *   [/Script/DALivelihoods.DASettlementLawSubsystem]
 *   JurisdictionRadiusCm=250000
 */
UCLASS(Config = Game)
class DALIVELIHOODS_API UDASettlementLawSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** The law at Location right now, from the settlements in this world. */
	FDALawContext GetLawAt(const FVector& Location) const;

protected:
	/** How far from a settlement its region's law (and its people's eyes and gossip) reaches. Beyond it is no one's land. */
	UPROPERTY(Config)
	float JurisdictionRadiusCm = 250000.f;

private:
	bool bInstalled = false;
};
