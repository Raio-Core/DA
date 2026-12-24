// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Permadeath/DADeathWardSubsystem.h"
#include "Engine/World.h"

UDADeathWardSubsystem* UDADeathWardSubsystem::GetServer(const UObject* WorldContextObject)
{
	const UWorld* World = WorldContextObject ? WorldContextObject->GetWorld() : nullptr;
	return World ? World->GetSubsystem<UDADeathWardSubsystem>() : nullptr;
}

bool UDADeathWardSubsystem::ShouldCreateSubsystem(UObject* Outer) const
{
	const UWorld* World = Cast<UWorld>(Outer);
	return World && World->IsGameWorld() && World->GetNetMode() != NM_Client;
}

EDAWardOutcome UDADeathWardSubsystem::TryConsumeWard(ADAPlayerState& Player, const FDAIncomingDeath& IncomingDeath)
{
	// TODO(Permadeath): the steps under "A death, step by step" in Docs/TDD/20-Permadeath-And-Wards.md.
	return EDAWardOutcome::NotNeeded;
}
