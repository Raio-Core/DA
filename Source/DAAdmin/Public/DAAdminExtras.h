// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAdminTypes.h"

class FDAAdminRegistry;

/**
 * Extra admin commands on top of the core set in DAAdminBuiltins.cpp: read-only debug views (stats, NPCs, markets,
 * zones, guilds, the simulation clock), world and simulation controls, and grey-box building.
 *
 * Each command's rules live in one plain table (GetSpecs) so they can be unit-tested; RegisterAll binds a handler
 * to each and registers it in FDAAdminRegistry like any other command.
 *
 * Release builds: read-only views and item removal stay in Shipping, locked to staff roles like the core moderation
 * commands. Everything that changes the world, the rules or the economy is bDevOnly and compiled out of Shipping
 * with the core developer cheats (DA_WITH_DEV_CHEATS).
 */
struct DAADMIN_API FDAAdminExtraSpec
{
	const TCHAR* Name = TEXT("");
	const TCHAR* Usage = TEXT("");
	const TCHAR* Help = TEXT("");
	const TCHAR* Category = TEXT("");
	EDAAdminRole MinRole = EDAAdminRole::Developer;
	/** Needs a caller with a body (not the server console). */
	bool bNeedsCaller = false;
	/** Changes the world, rules or economy. */
	bool bChangesWorld = false;
	/** Compiled out of Shipping. Every bChangesWorld command except moderation (take) is dev-only. */
	bool bDevOnly = false;
};

namespace DAAdminExtras
{
	/** Every extra command, whether or not this build registers it. */
	DAADMIN_API TConstArrayView<FDAAdminExtraSpec> GetSpecs();

	/** The spec named Name (any case), or null. */
	DAADMIN_API const FDAAdminExtraSpec* FindSpec(const FString& Name);

	/** Registers every extra command this build allows (dev-only ones only when DA_WITH_DEV_CHEATS). */
	void RegisterAll(FDAAdminRegistry& Registry);
}
