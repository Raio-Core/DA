// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "DAQuestPurse.h"
#include "Economy/DAEconomyJournal.h"
#include "Economy/DAEconomySubsystem.h"
#include "DANpcSimulationSubsystem.h"
#include "Economy/DACoinPurse.h"

int64 FDAQuestSimPurse::GetCoins(FDANpcId Npc) const
{
	const UDANpcSimulationSubsystem* Subsystem = Sim.Get();
	const FDANpcRecord* Record = Subsystem ? Subsystem->GetSimulation().FindNpc(Npc) : nullptr;
	return Record && Record->IsAlive() ? FMath::Max<int64>(0, Record->Coins) : 0;
}

bool FDAQuestSimPurse::TryTake(FDANpcId Npc, int64 Amount)
{
	if (Amount <= 0)
	{
		return Amount == 0;
	}
	UDANpcSimulationSubsystem* Subsystem = Sim.Get();
	FDANpcRecord* Record = Subsystem ? Subsystem->GetMutableLivingNpc(Npc) : nullptr;
	if (!Record || Record->Coins < Amount)
	{
		return false;
	}
	Record->Coins -= Amount;
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(Subsystem))
	{
		Economy->PostCoin(DAEconomyHolders::NpcPurses, -Amount);
	}
	return true;
}

bool FDAQuestSimPurse::Give(FDANpcId Npc, int64 Amount)
{
	if (Amount <= 0)
	{
		return Amount == 0;
	}
	UDANpcSimulationSubsystem* Subsystem = Sim.Get();
	FDANpcRecord* Record = Subsystem ? Subsystem->GetMutableLivingNpc(Npc) : nullptr;
	if (!Record || Record->Coins > FDACoinPurse::MaxCoins - Amount)
	{
		return false;
	}
	Record->Coins += Amount;
	if (UDAEconomySubsystem* Economy = UDAEconomySubsystem::Get(Subsystem))
	{
		Economy->PostCoin(DAEconomyHolders::NpcPurses, Amount);
	}
	return true;
}
