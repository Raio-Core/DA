// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Farming/DAFarmSimulation.h"
#include "Farming/DAFarmTypes.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAFarmSubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAFarmEventSignature, const FDAFarmEvent&, Event);

/**
 * Runs village fields, household plots and animal pens on the server. Every PassRealSeconds it steps the
 * FDAFarmSimulation by the world-clock time since the last pass, in the current season, against the NPC simulation's
 * records: harvests, eggs and meat land in NPC inventories, feed comes out of them.
 *
 * Server only: never created on a client, and nothing here is reachable from an RPC. Saved as the "DAFarms" world section.
 * Sites come from placed ADAFarmPlotMarker / ADAAnimalPenMarker actors, or from server code through RegisterPlot/RegisterPen.
 */
UCLASS()
class DALIVELIHOODS_API UDAFarmSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAFarmSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;
	virtual void Deinitialize() override;

	/** Adds a plot (or moves a known one). A known plot keeps its crop state, so a saved world is not reset. Server only. */
	bool RegisterPlot(const FDAFarmPlot& Plot);

	/** Adds a pen with its starting animals (or moves a known one, keeping its animals). Server only. */
	bool RegisterPen(const FDAAnimalPen& Pen);

	/** Runs a pass now (debug, tests with a world). */
	void RunPass();

	/** Where this NPC is farming right now, for NPC bodies to walk to: true if they did a farm job in the last few sim hours. */
	UFUNCTION(BlueprintCallable, Category = "DA|Farming")
	bool GetCurrentWorkSite(FDANpcId NpcId, FVector& OutLocation) const;

	UFUNCTION(BlueprintCallable, Category = "DA|Farming")
	bool GetPlot(FName SiteKey, FDAFarmPlot& OutPlot) const;

	UFUNCTION(BlueprintCallable, Category = "DA|Farming")
	bool GetPen(FName SiteKey, FDAAnimalPen& OutPen) const;

	UFUNCTION(BlueprintPure, Category = "DA|Farming")
	EDASeason GetSeason() const;

	/** Everything that happened on the farms in the last pass. Server only. */
	UPROPERTY(BlueprintAssignable, Category = "DA|Farming")
	FDAFarmEventSignature OnFarmEvent;

	const FDAFarmSimulation& GetFarms() const { return Farms; }
	const FDAFarmRules& GetRules() const { return Rules; }

private:
	FDAFarmSimulation Farms;
	FDAFarmRules Rules;
	double LastWorldHours = -1.0;
	FTimerHandle PassTimer;
};
