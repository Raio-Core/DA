// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "DAInteractable.generated.h"

class APawn;

UINTERFACE(MinimalAPI)
class UDAInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Something the local player can walk up to and use: a shopkeeper, a door, a lever. The client's interaction prompt
 * finds the actor in front of the player, shows GetInteractionPrompt and calls OnInteractLocal when the player presses
 * the interact key.
 *
 * Client side only. OnInteractLocal is where an implementation opens its screen or sends its own server request;
 * anything that changes the world must go through a validated server RPC that re-checks distance and rules itself.
 */
class DAGAMEPLAY_API IDAInteractable
{
	GENERATED_BODY()

public:
	/** What to show, for example "Talk to Mira". Empty means not usable right now, so no prompt appears. */
	virtual FText GetInteractionPrompt(const APawn* Interactor) const { return FText::GetEmpty(); }

	/** How close the player must be, in cm. */
	virtual float GetInteractionRange() const { return 250.f; }

	/** The player pressed interact. Runs on the local client. */
	virtual void OnInteractLocal(APawn* Interactor) {}
};
