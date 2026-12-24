// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PublicWorks/DAPublicWorksTypes.h"
#include "DAPublicWorksComponent.generated.h"

class ADAPublicWorkSite;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_FourParams(FDAOnPublicWorkContribution, FName, WorkId, FName, ItemId, int64, Accepted, EDAPublicWorksResult, Result);

/**
 * A player's way to give toward public works. Created on each player state by UDAPublicWorksSubsystem at login.
 * Requests carry only intent (which site, which item, how many, how much coin); the server checks reach, the save
 * state, the bag and the purse, takes no more than the work still needs, and answers through OnContributionResult.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DALIVELIHOODS_API UDAPublicWorksComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAPublicWorksComponent();

	/** Give up to Count of ItemId from your bags. Extra beyond what the repair still needs stays in your bags. */
	UFUNCTION(BlueprintCallable, Category = "Public Works")
	void RequestContributeItems(ADAPublicWorkSite* Site, FName ItemId, int32 Count);

	/** Give up to Coins from your purse. Extra beyond what the repair still needs stays in your purse. */
	UFUNCTION(BlueprintCallable, Category = "Public Works")
	void RequestContributeCoins(ADAPublicWorkSite* Site, int64 Coins);

	UPROPERTY(BlueprintAssignable, Category = "Public Works")
	FDAOnPublicWorkContribution OnContributionResult;

private:
	bool PassRateLimit();

	UFUNCTION(Server, Reliable)
	void Server_ContributeItems(ADAPublicWorkSite* Site, FName ItemId, int32 Count);

	UFUNCTION(Server, Reliable)
	void Server_ContributeCoins(ADAPublicWorkSite* Site, int64 Coins);

	UFUNCTION(Client, Reliable)
	void Client_Result(FName WorkId, FName ItemId, int64 Accepted, EDAPublicWorksResult Result);

	double LastRequestTime = -1000.0;
};
