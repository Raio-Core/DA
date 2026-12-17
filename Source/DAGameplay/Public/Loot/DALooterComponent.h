// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Loot/DALootRules.h"
#include "DALooterComponent.generated.h"

class ADALootContainer;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FDAOnLootRequestRejected, EDALootResult, Reason);

/**
 * Lets a player take items out of loot containers. Lives on ADAPlayerState, which the player's connection owns,
 * because a Server RPC cannot be sent through an actor the client does not own (the container).
 *
 * The RPCs carry only the container (a network reference) and a slot index. The server checks the container
 * exists, the player's body is alive and in range, the exclusive window, and the inventory rules, then moves
 * the items itself. Nothing the client sends names or describes an item.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDALooterComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDALooterComponent(const FObjectInitializer& ObjectInitializer = FObjectInitializer::Get());

	/** Ask the server for the whole stack in one container slot. */
	UFUNCTION(BlueprintCallable, Category = "Loot|Requests")
	void RequestTakeSlot(ADALootContainer* Container, int32 SlotIndex);

	/** Ask the server for every stack that fits. */
	UFUNCTION(BlueprintCallable, Category = "Loot|Requests")
	void RequestTakeAll(ADALootContainer* Container);

	/** Server: the checks and the move behind RequestTakeSlot, for server-side callers and tests. */
	EDALootResult TakeSlot(ADALootContainer* Container, int32 SlotIndex);

	/** Server: the checks and the move behind RequestTakeAll. */
	EDALootResult TakeAll(ADALootContainer* Container);

	/** The server turned down one of this client's loot requests. Fires on the owning client. */
	UPROPERTY(BlueprintAssignable, Category = "Loot")
	FDAOnLootRequestRejected OnRequestRejected;

protected:
	/** Requests closer together than this are refused, so a client cannot flood the server. */
	UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Loot|Tuning", meta = (ClampMin = "0.0", UIMin = "0.0", Units = "s"))
	float MinSecondsBetweenRequests = 0.1f;

private:
	UFUNCTION(Server, Reliable)
	void ServerTakeSlot(ADALootContainer* Container, int32 SlotIndex);

	UFUNCTION(Server, Reliable)
	void ServerTakeAll(ADALootContainer* Container);

	/** Unreliable so a client spamming bad requests cannot fill its own reliable buffer from our side. */
	UFUNCTION(Client, Unreliable)
	void ClientRequestRejected(EDALootResult Reason);

	/** Server: common checks before either request. */
	EDALootResult PreCheck(const ADALootContainer* Container);

	void Reject(const TCHAR* What, EDALootResult Reason);

	double LastRequestTime = -1.0;
};
