// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "UObject/Interface.h"
#include "DAServerInteraction.generated.h"

class ADAPlayerState;
class APawn;

/** How a server interaction went. Anything but Ok changed nothing. */
UENUM(BlueprintType)
enum class EDAInteractResult : uint8
{
	Ok,
	/** The target is gone, or is not something that can be used. */
	InvalidTarget,
	/** The player's pawn is too far from the target (measured by the server). */
	OutOfRange,
	/** The player is dead, downed or has no pawn. */
	NotAlive,
	/** A skill check was made and lost. The try is spent; nothing else changed. */
	CheckFailed,
	/** Used up, already taken, or not ready again yet. */
	NotAvailable,
	/** The items would not fit in the player's inventory. */
	NoRoom,
	/** Missing a tool, coin or item the action needs. */
	MissingRequirement,
	/** Requests are coming too fast. */
	TooFrequent,
	/** The player's skill is too low for this. */
	NotSkilled,
	/** The target said no and has told the player why itself. */
	Refused,
};

UINTERFACE(MinimalAPI, meta = (CannotImplementInterfaceInBlueprint))
class UDAServerInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * The server half of using something in the world: butchering a carcass, working a gathering node, reading a job
 * board. Actors implement this next to IDAInteractable (the client prompt). IDAInteractable::OnInteractLocal calls
 * UDAInteractionComponent::RequestInteract, the server checks the player is alive and in range, then calls this.
 *
 * Implementations decide everything from server state. The client only says which actor it wants to use.
 */
class DAGAMEPLAY_API IDAServerInteractable
{
	GENERATED_BODY()

public:
	/** Server: Player (alive, pawn already checked to be within GetServerInteractRange) uses this actor. */
	virtual EDAInteractResult ServerInteract(ADAPlayerState& Player, APawn& Pawn) { return EDAInteractResult::InvalidTarget; }

	/** How close, in cm, the server requires the pawn to be. Keep it a little above the client's prompt range. */
	virtual float GetServerInteractRange() const { return 350.f; }

	/**
	 * Server: Player (checked the same way) tries to steal from this actor instead of using it: a villager's purse.
	 * Most actors have nothing to steal. The actor decides everything, including whether it is a crime.
	 */
	virtual EDAInteractResult ServerSteal(ADAPlayerState& Player, APawn& Pawn) { return EDAInteractResult::InvalidTarget; }
};

/** Fired on the server after an actor answered an interaction. One hook for every world: filter by the player's world. */
DECLARE_MULTICAST_DELEGATE_ThreeParams(FDAOnServerInteractedNative, ADAPlayerState& /*Player*/, AActor& /*Target*/, EDAInteractResult /*Result*/);

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnInteractResult, AActor*, Target, EDAInteractResult, Result);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FDAOnInteractNotice, const FText&, Text, bool, bBad);

/**
 * A player's one channel for using world actors that change server state. Lives on ADAPlayerState.
 *
 * Authority: the only thing the client sends is the actor. The server re-checks liveness, distance (from the pawn the
 * server knows) and a rate limit, and the actor's own ServerInteract decides the rest.
 */
UCLASS(ClassGroup = (DA), meta = (BlueprintSpawnableComponent))
class DAGAMEPLAY_API UDAInteractionComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAInteractionComponent();

	static FDAOnServerInteractedNative OnServerInteractedNative;

	/** The interaction component of the player controlling Interactor (local client or server), or null. */
	static UDAInteractionComponent* FindFor(const APawn* Interactor);

	/** Ask the server to use Target. The answer arrives through OnInteractResult on the owning client. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void RequestInteract(AActor* Target);

	/**
	 * Ask the server to steal from Target (pick a villager's pocket) instead of using it. Same checks as RequestInteract;
	 * the answer arrives through OnInteractResult. Bind it to its own input; no screen calls it yet.
	 */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void RequestSteal(AActor* Target);

	/** Ask the server to hold out a dowsing rod where the player stands. The answer comes as a notice. */
	UFUNCTION(BlueprintCallable, Category = "Interaction")
	void RequestDowse();

	/** Server: the same checks and call as a client request. For bots and tests. */
	EDAInteractResult ServerTryInteract(AActor* Target);

	/** Server: the same checks as ServerTryInteract, then the target's ServerSteal. */
	EDAInteractResult ServerTrySteal(AActor* Target);

	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FDAOnInteractResult OnInteractResult;

	/** Server: one line for this player alone, such as the dice they just rolled. bBad colours it as a setback. */
	void ServerNotify(const FText& Text, bool bBad = false);

	/** Fires on the owning client for each line the server sent it. */
	UPROPERTY(BlueprintAssignable, Category = "Interaction")
	FDAOnInteractNotice OnNotice;

	/** Smallest gap between two requests, in seconds. */
	UPROPERTY(EditDefaultsOnly, Category = "Interaction", meta = (ClampMin = "0.0", Units = "s"))
	float MinRequestInterval = 0.25f;

private:
	UFUNCTION(Server, Reliable)
	void Server_Interact(AActor* Target);

	UFUNCTION(Server, Reliable)
	void Server_Dowse();

	UFUNCTION(Server, Reliable)
	void Server_Steal(AActor* Target);

	/** Rate limit, liveness and range from the server's pawn, then the target's ServerInteract or ServerSteal. */
	EDAInteractResult ServerTryUse(AActor* Target, bool bSteal);

	/** Rate limit, rod and liveness, then FDADowsingLogic over everything in reach. */
	void ServerTryDowse();

	/** The owner's pawn, or null when they have none or are dead or downed. */
	APawn* GetLivingPawn() const;

	UFUNCTION(Client, Unreliable)
	void Client_InteractResult(AActor* Target, EDAInteractResult Result);

	UFUNCTION(Client, Reliable)
	void Client_Notice(const FText& Text, bool bBad);

	double LastRequestTime = -1.0e9;
	double LastDowseTime = -1.0e9;
};
