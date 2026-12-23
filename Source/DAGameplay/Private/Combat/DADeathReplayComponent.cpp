// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DADeathReplayComponent.h"

UDADeathReplayComponent::UDADeathReplayComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	SetIsReplicatedByDefault(true);
}

void UDADeathReplayComponent::ClientReceiveReplay_Implementation(const FDADeathReplay& Replay)
{
	LastReplay = Replay;
	OnReplay.Broadcast();
}
