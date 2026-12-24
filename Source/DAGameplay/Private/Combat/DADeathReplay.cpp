// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#include "Combat/DADeathReplay.h"
#include "Combat/DACombatSettings.h"

const FDADeathReplaySettings& FDADeathReplaySettings::Get()
{
	return GetDefault<UDACombatSettings>()->DeathReplay;
}

bool FDADeathReplaySettings::Allows(EDAZoneRiskTier Tier, bool bKilledByPlayer) const
{
	const FDADeathReplayTierRule& Rule = Tier == EDAZoneRiskTier::Safe ? Heartland : Tier == EDAZoneRiskTier::Partial ? Borderland : Wilds;
	return bEnabled && (bKilledByPlayer ? Rule.bAgainstPlayers : Rule.bAgainstEnemies);
}
