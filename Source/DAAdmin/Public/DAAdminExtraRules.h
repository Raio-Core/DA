// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

class FDAAdminRegistry;

/** What "da zonetier" was asked for. */
enum class EDAAdminTierChoice : uint8
{
	Invalid,
	Off,
	Safe,
	Partial,
	Full,
};

/**
 * Pure helpers behind the rule-setting admin commands (setattr, infamy, zonetier, guildcoins, siege, guildclock,
 * guildskip). Kept free of the world so they can be unit-tested.
 */
namespace DAAdminExtraRules
{
	/** "safe", "partial", "full" or "off", any case. Anything else is Invalid. */
	DAADMIN_API EDAAdminTierChoice ParseTierChoice(const FString& Word);

	/**
	 * A siege named by its number ("12") or by its territory ID ("Stonebridge"). Exactly one of the outputs is set:
	 * OutSiegeId > 0 for a number, OutTerritoryId for anything else. False for an empty word or a number below 1.
	 */
	DAADMIN_API bool ParseSiegeTarget(const FString& Word, int64& OutSiegeId, FName& OutTerritoryId);

	/** "2h 5m 10s" style length for guild clock replies; negative lengths read as 0s. */
	DAADMIN_API FString FormatSeconds(int64 Seconds);
}

namespace DAAdminBuiltins
{
	/** Registers the rule-setting commands. Everything that changes the world exists only in builds with DA_WITH_DEV_CHEATS. */
	void RegisterExtraRules(FDAAdminRegistry& Registry);
}
