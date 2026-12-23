// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DANpcTypes.h"
#include "DANpcBodyErrands.generated.h"

/** Where an NPC body is headed, from what the simulation says the NPC is doing. Cosmetic: it never changes the record. */
UENUM(BlueprintType)
enum class EDANpcBodyErrand : uint8
{
	/** No body logic yet (just spawned) or dead. */
	None,
	/** Resting: walks home and stays there. */
	Home,
	/** Working (crafting): walks to its own spot in the settlement's work area and works there. */
	Work,
	/** Just traded on the regional market: walks to the market area and lingers a while. */
	Market,
	/** Idle: strolls between random points around the settlement's gathering area, pausing at each. */
	Wander,
	/** Their routine has them eating or drinking at the tavern. */
	Tavern,
	/** Their routine or a service has them at prayer. */
	Pray,
	/** At a town event. */
	Festival,
};

/**
 * The places bodies of one region walk to. Registered by whatever owns the region in the level (ADASettlement in
 * DALivelihoods); a region with none uses the NPC's home for everything.
 */
USTRUCT(BlueprintType)
struct DASIMULATION_API FDANpcRegionPlaces
{
	GENERATED_BODY()

	/** Centre of the workshops and yards. Each NPC gets its own fixed spot inside WorkRadius. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places")
	FVector WorkCentre = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places", meta = (ClampMin = "0.0", Units = "cm"))
	float WorkRadius = 1500.f;

	/** Centre of the market square, where traders go after a market visit. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places")
	FVector MarketCentre = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places", meta = (ClampMin = "0.0", Units = "cm"))
	float MarketRadius = 800.f;

	/** Centre of where idle NPCs stroll. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places")
	FVector WanderCentre = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places", meta = (ClampMin = "0.0", Units = "cm"))
	float WanderRadius = 2500.f;

	// A radius of 0 means the place was not set: the market square stands in for it.

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places")
	FVector TavernCentre = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places", meta = (ClampMin = "0.0", Units = "cm"))
	float TavernRadius = 0.f;

	/** The chapel, shrine or standing stone people pray at. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places")
	FVector PrayerCentre = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places", meta = (ClampMin = "0.0", Units = "cm"))
	float PrayerRadius = 0.f;

	/** Where the town gathers for feasts. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places")
	FVector FestivalCentre = FVector::ZeroVector;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "NPC Places", meta = (ClampMin = "0.0", Units = "cm"))
	float FestivalRadius = 0.f;

	/** Centre and radius of an errand people gather for (Market, Tavern, Pray, Festival). False for the others. */
	bool GetGathering(EDANpcBodyErrand Errand, FVector& OutCentre, float& OutRadius) const;

	/** Places for a region nobody registered: everything happens around the NPC's home. */
	static FDANpcRegionPlaces AroundHome(const FVector& Home, float Radius);
};

/** The pure rules behind body errands, kept apart from the actor so they can be unit tested. */
struct DASIMULATION_API FDANpcBodyErrands
{
	/**
	 * What the body should be doing. A market visit (bVisitingMarket, set for a while after the record's next trade
	 * time moves on) wins over idling but not over resting or working, which the simulation is actually spending time on.
	 */
	static EDANpcBodyErrand Choose(EDANpcAction Action, bool bVisitingMarket);

	/** The same for an NPC on a daily routine: an idle one goes where its activity is. None = as above. */
	static EDANpcBodyErrand Choose(EDANpcAction Action, EDANpcRoutineActivity Activity, bool bVisitingMarket);

	/** A point in the disc of Radius around Centre (Z kept), the same for the same Seed and Salt. */
	static FVector PointInDisc(const FVector& Centre, float Radius, uint64 Seed, uint64 Salt);
};
