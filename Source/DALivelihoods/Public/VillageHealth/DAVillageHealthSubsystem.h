// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Farming/DAFarmTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "VillageHealth/DAVillageHealthTypes.h"
#include "DAVillageHealthSubsystem.generated.h"

class ADAVillageHealthState;

/**
 * Server half of village health. Every PassSeconds it reads each placed ADASettlement's region from the NPC simulation
 * (people, hunger, work, grain, deaths, remembered crimes), the farms (fields in growth, crops left to rot) and the
 * Rootrot creatures near it, turns that into FDAVillageHealth with FDAVillageHealthMath, and hands the list to
 * ADAVillageHealthState for clients.
 *
 * Server only: never created on a client. It reads the simulation and changes nothing in it; no item, coin or NPC is
 * touched. Nothing here is saved: everything is read fresh from saved systems, except markers set through SetMarker
 * (see the TDD's open questions).
 */
UCLASS()
class DALIVELIHOODS_API UDAVillageHealthSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAVillageHealthSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/**
	 * Server: puts a marker at a settlement, e.g. a white cross by a well that server code has fouled. Same Key replaces.
	 * DurationWorldHours 0 = until ClearMarker. There is no well simulation yet; this is the hook for one.
	 */
	UFUNCTION(BlueprintCallable, Category = "DA|Village Health")
	bool SetMarker(FName SettlementRegion, FName Key, EDAVillageMarkerKind Kind, FVector Location, float DurationWorldHours = 0.f);

	/** Server: removes a marker set with SetMarker. */
	UFUNCTION(BlueprintCallable, Category = "DA|Village Health")
	bool ClearMarker(FName SettlementRegion, FName Key);

	/** Server: the last computed health of a settlement. */
	UFUNCTION(BlueprintCallable, Category = "DA|Village Health")
	bool GetVillageHealth(FName SettlementRegion, FDAVillageHealth& OutHealth) const;

	/** Runs a pass now (debug, tests with a world). */
	void RunPass();

private:
	struct FManualMarker
	{
		EDAVillageMarkerKind Kind = EDAVillageMarkerKind::FouledWell;
		FVector Location = FVector::ZeroVector;
		/** NPC-simulation seconds; 0 = never. */
		double ExpiresSimTime = 0.0;
	};

	struct FRottedPlot
	{
		FName PlotRegion;
		FVector Location = FVector::ZeroVector;
		/** Farm-simulation seconds when the crop rotted. */
		double FarmSimTime = 0.0;
	};

	UFUNCTION()
	void HandleFarmEvent(const FDAFarmEvent& Event);

	double NowSimSeconds() const;
	void EnsureState();

	TWeakObjectPtr<ADAVillageHealthState> State;
	FTimerHandle PassTimer;
	TMap<FName, FDAVillageHealth> Last;
	TMap<FName, TMap<FName, FManualMarker>> ManualMarkers;
	TMap<FName, FRottedPlot> RottedPlots;
	bool bBoundFarms = false;
};
