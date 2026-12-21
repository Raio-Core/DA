// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "World/DARootrotAndCrises.h"
#include "DAWorldCrisisSubsystem.generated.h"

/**
 * Server-authoritative world subsystem running the Rootrot spread network and world crises.
 */
UCLASS()
class DASIMULATION_API UDAWorldCrisisSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDAWorldCrisisSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Rootrot")
	void ServerRegisterRootrotNode(const FDARootrotNode& Node);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Rootrot")
	void ServerSaltNode(FName NodeId, bool bEnableSalt);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Rootrot")
	void ServerBurnNode(FName NodeId, float BurnAmount, bool bCompleteBurn);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Rootrot")
	void ServerStepRootrot(float SpreadRate, float DaysElapsed);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Crises")
	int64 ServerTriggerCrisis(EDAWorldCrisisKind Kind, FName RegionId, float Severity);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Crises")
	bool ServerContributeToCrisis(int64 CrisisId, float Contribution);

	UFUNCTION(BlueprintPure, Category = "DA|Crises")
	TArray<FDAWorldCrisisEvent> GetActiveCrises() const;

private:
	bool HasServerAuthority() const;

	int64 NextCrisisId = 1;
	TMap<FName, FDARootrotNode> RootrotNodes;
	TArray<FDAWorldCrisisEvent> Crises;
};
