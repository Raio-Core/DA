// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/DACausalEcology.h"
#include "DACausalEcologySubsystem.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnRegionEcologyChanged, FName, RegionId, const FDARegionEcology&, State);

/**
 * Server-authoritative world subsystem tracking causal ecological ripples per region.
 */
UCLASS()
class DASIMULATION_API UDACausalEcologySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDACausalEcologySubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Ecology")
	void RecordPreyHunted(FName RegionId, float Amount);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Ecology")
	void RecordRootrotSpread(FName RegionId, float Amount);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Ecology")
	void RecordRootrotBurned(FName RegionId, float BurnAmount, bool bCompleteBurn);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Ecology")
	void RecordWellFouled(FName RegionId, float Severity);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Ecology")
	void RecordWellCleansed(FName RegionId, float Amount);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Ecology")
	void SetSaltBarrierActive(FName RegionId, bool bActive);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Ecology")
	void StepAllRegions(float DaysElapsed);

	UFUNCTION(BlueprintPure, Category = "DA|Ecology")
	FDARegionEcology GetRegionEcology(FName RegionId) const;

	UFUNCTION(BlueprintPure, Category = "DA|Ecology")
	float GetWolfRaidRisk(FName RegionId) const;

	UFUNCTION(BlueprintPure, Category = "DA|Ecology")
	float GetHerbYieldMultiplier(FName RegionId) const;

	UFUNCTION(BlueprintPure, Category = "DA|Ecology")
	float GetMigrationPressure(FName RegionId) const;

	UPROPERTY(BlueprintAssignable, Category = "DA|Ecology")
	FDAOnRegionEcologyChanged OnRegionEcologyChanged;

private:
	bool HasServerAuthority() const;
	FDARegionEcology& FindOrAddRegion(FName RegionId);

	TMap<FName, FDARegionEcology> Regions;
};
