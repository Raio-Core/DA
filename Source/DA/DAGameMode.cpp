// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAGameMode.h"
#include "DAPlayerState.h"

ADAGameMode::ADAGameMode()
{
	// The player state owns the Ability System Component (survives respawn).
	PlayerStateClass = ADAPlayerState::StaticClass();
}

