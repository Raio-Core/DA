// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Renown/DARenownSettings.h"
#include "Renown/DATownGuard.h"

#define LOCTEXT_NAMESPACE "DARenownSettings"

UDARenownSettings::UDARenownSettings()
{
	Deeds.Add(EDARenownDeed::HelpedTownsfolk, FDARenownDeedRule(4.f, 3.f));
	Deeds.Add(EDARenownDeed::HuntedForTown, FDARenownDeedRule(4.f, 1.f));
	Deeds.Add(EDARenownDeed::FinishedEscort, FDARenownDeedRule(8.f, 4.f));
	Deeds.Add(EDARenownDeed::BroughtDownOutlaw, FDARenownDeedRule(5.f, 2.f));
	Deeds.Add(EDARenownDeed::KilledInnocent, FDARenownDeedRule(-15.f, -15.f));
	Deeds.Add(EDARenownDeed::KilledGuard, FDARenownDeedRule(-20.f, -10.f));
	Deeds.Add(EDARenownDeed::KilledPlayer, FDARenownDeedRule(-12.f, -8.f));
	Deeds.Add(EDARenownDeed::PaidAmnesty, FDARenownDeedRule(10.f, 1.f));

	// General titles, then each founding power's own word for its best friends.
	Titles.Emplace(NAME_None, 30.f, LOCTEXT("Friend", "Friend of {Faction}"));
	Titles.Emplace(NAME_None, 75.f, LOCTEXT("Champion", "Champion of {Faction}"));
	Titles.Emplace(NAME_None, -50.f, LOCTEXT("Outlaw", "Outlaw to {Faction}"));
	Titles.Emplace(NAME_None, -85.f, LOCTEXT("Scourge", "Scourge of {Faction}"));
	Titles.Emplace(TEXT("Faction_EmberCrown"), 75.f, LOCTEXT("HearthShield", "Shield of the Hearth"));
	Titles.Emplace(TEXT("Faction_Wyrdkin"), 75.f, LOCTEXT("BarrowKin", "Barrow-Kin"));
	Titles.Emplace(TEXT("Faction_GreyCloister"), 75.f, LOCTEXT("BellSworn", "Bell-Sworn"));
	Titles.Emplace(TEXT("Faction_SteppeHosts"), 75.f, LOCTEXT("SaltRider", "Rider of the Salt"));
	Titles.Emplace(TEXT("Faction_FreeCompanies"), 75.f, LOCTEXT("GoodAsCoin", "Good as Coin"));
}

const FDARenownReaction& UDARenownSettings::GetReaction(FName Faction) const
{
	const FDARenownReaction* Own = FactionReactions.Find(Faction);
	return Own ? *Own : DefaultReaction;
}

#undef LOCTEXT_NAMESPACE
