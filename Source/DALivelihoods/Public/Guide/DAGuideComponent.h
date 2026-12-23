// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/NetSerialization.h"
#include "Guide/DAGuideLogic.h"
#include "Items/DAItemTypes.h"
#include "DAGuideComponent.generated.h"

class ADAPlayerState;

/**
 * One player's progress through the first-hour guide, and where their current step can be done. Created on each player
 * state by UDAGuideSubsystem at login; seen only by its owner.
 *
 * The server marks steps from things it saw happen. It gives nothing for them: this is a signpost, not a quest.
 */
UCLASS(ClassGroup = (DA))
class DALIVELIHOODS_API UDAGuideComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDAGuideComponent();

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	// ---- Read (owning client and server) ----

	/** False until the server has decided about this player (guide off, or their first moments in the world). */
	bool IsActive() const { return bGuiding; }
	uint8 GetProgress() const { return Progress; }
	EDAGuideStep GetCurrentStep() const;

	/** Where the current step can be done. False when there is nothing near enough to point at. */
	bool GetPointer(FVector& OutLocation) const;

	// ---- Client request ----

	/**
	 * The player opened Merchant's stall. Browsing is local to the client, so the server is told, and checks the body
	 * really is at a stall. Only ever marks the shopkeeper step.
	 */
	void RequestNoteShopVisit(AActor* Merchant);

	// ---- Server only, C++ only: used by UDAGuideSubsystem ----

	void ServerStart(ADAPlayerState& Player);
	void ServerRestore(uint8 SavedProgress);
	void ServerMarkDone(EDAGuideStep Step);
	void ServerSetGuiding(bool bInGuiding) { bGuiding = bInGuiding; }
	void ServerSetPointer(const TOptional<FVector>& Location);

	/** Where the player was first seen this session, and whether that was in a town. Not replicated. */
	TOptional<FVector> WokeAt;
	bool bWokeInTown = false;

private:
	UFUNCTION(Server, Reliable)
	void Server_NoteShopVisit(AActor* Merchant);

	UFUNCTION()
	void HandleCraftFinished(FName RecipeId, EDAInventoryResult Result);

	/** Bit N = EDAGuideStep N done. */
	UPROPERTY(Replicated)
	uint8 Progress = 0;

	UPROPERTY(Replicated)
	bool bGuiding = false;

	UPROPERTY(Replicated)
	bool bHasPointer = false;

	UPROPERTY(Replicated)
	FVector_NetQuantize Pointer = FVector::ZeroVector;
};
