// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "PublicWorks/DAPublicWorksSabotage.h"
#include "DAPublicWorksSabotageComponent.generated.h"

class ADAPublicWorkSite;

/**
 * Started: Seconds is how long the attempt takes (stay in reach). Done: Detection says who saw. Anything else: why not.
 */
DECLARE_DYNAMIC_MULTICAST_DELEGATE_FiveParams(FDAOnPublicWorkSabotageResult, FName, WorkId, EDAPublicWorkSabotageKind, Kind, EDAPublicWorkSabotageResult,
	Result, EDAPublicWorkSabotageDetection, Detection, float, Seconds);

/**
 * A player's way to sabotage a public work. Created on each player state by UDAPublicWorksSabotageSubsystem at login.
 * Requests carry only intent (which site, which kind, how careful, and for a theft which pile); the server checks the
 * law, the tools, reach and the save state, times the attempt, and answers through OnSabotageResult.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DALIVELIHOODS_API UDAPublicWorksSabotageComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAPublicWorksSabotageComponent();

	/**
	 * Start sabotaging Site. Care 0 rushes (quicker, clumsier, louder), 1 is slow and careful (better work, quieter, but
	 * longer exposed). TakeItem is for a theft: an item on the repair board, "Coin", or None for the biggest pile.
	 */
	UFUNCTION(BlueprintCallable, Category = "Public Works|Sabotage")
	void RequestSabotage(ADAPublicWorkSite* Site, EDAPublicWorkSabotageKind Kind, float Care, FName TakeItem);

	/** Stop a running attempt. Nothing happens to the work. */
	UFUNCTION(BlueprintCallable, Category = "Public Works|Sabotage")
	void RequestCancelSabotage();

	UPROPERTY(BlueprintAssignable, Category = "Public Works|Sabotage")
	FDAOnPublicWorkSabotageResult OnSabotageResult;

	/** Server: tells the owning client how an attempt went. */
	void SendResult(FName WorkId, EDAPublicWorkSabotageKind Kind, EDAPublicWorkSabotageResult Result, EDAPublicWorkSabotageDetection Detection, float Seconds);

private:
	UFUNCTION(Server, Reliable)
	void Server_Sabotage(ADAPublicWorkSite* Site, EDAPublicWorkSabotageKind Kind, float Care, FName TakeItem);

	UFUNCTION(Server, Reliable)
	void Server_CancelSabotage();

	UFUNCTION(Client, Reliable)
	void Client_Result(FName WorkId, EDAPublicWorkSabotageKind Kind, EDAPublicWorkSabotageResult Result, EDAPublicWorkSabotageDetection Detection, float Seconds);
};
