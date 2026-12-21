// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Economy/DACaravansAndWorkOrders.h"
#include "DACaravanSubsystem.generated.h"

/**
 * Server-authoritative world subsystem managing regional trade caravans and player work orders.
 */
UCLASS()
class DAGAMEPLAY_API UDACaravanSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	static UDACaravanSubsystem* Get(const UObject* WorldContextObject);

	virtual bool ShouldCreateSubsystem(UObject* Outer) const override;

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Caravans")
	int64 ServerLaunchCaravan(FName OriginRegionId, FName DestinationRegionId, const FString& OwnerName,
		int64 CargoValueCoin, int32 GuardCount);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|Caravans")
	void ServerTickCaravans(float StepProgress, float BanditThreat);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|WorkOrders")
	int64 ServerPostWorkOrder(const FString& IssuerName, FName ItemId, int32 Quantity, int64 EscrowedRewardCoin);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|WorkOrders")
	bool ServerClaimWorkOrder(int64 OrderId, const FString& CrafterName);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|WorkOrders")
	bool ServerFulfillWorkOrder(int64 OrderId, const FString& CrafterName, int64& OutReleasedCoin);

	UFUNCTION(BlueprintCallable, BlueprintAuthorityOnly, Category = "DA|WorkOrders")
	bool ServerCancelWorkOrder(int64 OrderId, const FString& IssuerName, int64& OutRefundedCoin);

	UFUNCTION(BlueprintPure, Category = "DA|Caravans")
	TArray<FDACaravanContract> GetActiveCaravans() const;

	UFUNCTION(BlueprintPure, Category = "DA|WorkOrders")
	TArray<FDAPlayerWorkOrder> GetOpenWorkOrders() const;

private:
	bool HasServerAuthority() const;

	int64 NextCaravanId = 1;
	int64 NextOrderId = 1;
	uint32 RollCounter = 0;
	TArray<FDACaravanContract> Caravans;
	TArray<FDAPlayerWorkOrder> WorkOrders;
};
