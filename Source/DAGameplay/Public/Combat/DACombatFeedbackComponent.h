// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DACombatFeedback.h"
#include "Components/ActorComponent.h"
#include "DACombatFeedbackComponent.generated.h"

/**
 * Receives the hits the server says this player can see and hands them to UDACombatFeedbackSubsystem. Lives on
 * ADAPlayerState, which the player's connection owns, so each player is told only what they should see.
 */
UCLASS(ClassGroup = (DarkAge))
class DAGAMEPLAY_API UDACombatFeedbackComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDACombatFeedbackComponent();

	/** Unreliable: a lost spark is not worth resending. */
	UFUNCTION(Client, Unreliable)
	void ClientHitFeedback(const FDAHitFeedback& Hit);
};
