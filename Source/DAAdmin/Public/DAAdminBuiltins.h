// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAdminCore.h"

/**
 * The built-in command list: names, roles, usage and help. Plain data, shared by the server (which binds handlers
 * in DAAdminCommands.cpp) and the client (which registers a DA.Admin.<Name> console command per entry, so tab
 * completion and help work before the server answers). The role here is the default; UDAAdminSettings can raise
 * or lower it within the limits of FDAAdminPermissions::ApplyOverride.
 */
namespace DAAdminBuiltins
{
	DAADMIN_API const TArray<FDAAdminCommandSpec>& GetSpecs();

	/** The spec named Name (lower case), or null. */
	DAADMIN_API const FDAAdminCommandSpec* FindSpec(const FString& Name);
}
