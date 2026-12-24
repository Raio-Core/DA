// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "Combat/DADeathReplay.h"
#include "Components/ActorComponent.h"
#include "DADeathReplayComponent.generated.h"

/** Brings a player the record of their own death, and keeps the last one. Lives on ADAPlayerState, so it outlasts the body. */
UCLASS(ClassGroup = (DarkAge))
class DAGAMEPLAY_API UDADeathReplayComponent : public UActorComponent
{
	GENERATED_BODY()

public:
	UDADeathReplayComponent();

	/** Reliable: sent once a death, to the dead player only. */
	UFUNCTION(Client, Reliable)
	void ClientReceiveReplay(const FDADeathReplay& Replay);

	const FDADeathReplay& GetLastReplay() const { return LastReplay; }

	/** On the dead player's machine: GetLastReplay is new. */
	FSimpleMulticastDelegate OnReplay;

private:
	FDADeathReplay LastReplay;
};
