// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "DAWorldPopulatorSubsystem.generated.h"

struct FDASitePlacement
{
	FString Id;
	FString Kind;
	FVector Location = FVector::ZeroVector;
	FName Faction;
};

/**
 * Server-side world populator for Lvl_SunderedReach and Lvl_Hollow.
 * When a level starts with no placed shrines, reads Data/World/sundered_reach_sites.json
 * and populates Respawn Shrines, Crafting Stations, Gather Nodes, and Enemy Spawn Regions.
 */
UCLASS()
class DA_API UDAWorldPopulatorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;
	virtual void OnWorldBeginPlay(UWorld& InWorld) override;

	static bool ParseSitesJson(const FString& JsonText, TArray<FDASitePlacement>& OutSites);

private:
	void PopulateSunderedReach(UWorld& World, const TArray<FDASitePlacement>& Sites);
	void PopulateHollow(UWorld& World);
	void SpawnSettlementKit(UWorld& World, const FVector& Center, const FText& ShrineLabel);
};
