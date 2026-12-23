// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Renown/DATownGuard.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerState.h"
#include "Renown/DARenownSubsystem.h"

void ADATownGuard::SetGuard(FDANpcId InNpc, FName InFactionId)
{
	Npc = InNpc;
	FactionId = InFactionId;
}

bool ADATownGuard::CanTargetPlayer(const APawn* Pawn) const
{
	const UDARenownSubsystem* Renown = UDARenownSubsystem::Get(this);
	return Renown && Pawn && Renown->IsWantedBy(Pawn->GetPlayerState(), FactionId);
}
