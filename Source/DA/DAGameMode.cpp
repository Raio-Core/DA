// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAGameMode.h"
#include "Character/DACharacterSubsystem.h"
#include "DAPlayerState.h"
#include "GameFramework/Controller.h"

ADAGameMode::ADAGameMode()
{
	// The player state owns the Ability System Component (survives respawn).
	PlayerStateClass = ADAPlayerState::StaticClass();
}

void ADAGameMode::ChangeName(AController* Controller, const FString& NewName, bool bNameChange)
{
	FString AllowedName = NewName;
	const UDACharacterSubsystem* Characters = UDACharacterSubsystem::GetServer(this);
	if (Characters && Controller && Controller->PlayerState
		&& !Characters->FilterPlayerName(*Controller->PlayerState, bNameChange, AllowedName))
	{
		return;
	}
	Super::ChangeName(Controller, AllowedName, bNameChange);
}
