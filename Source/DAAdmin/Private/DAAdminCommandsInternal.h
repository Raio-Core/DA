// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "DAAdminCore.h"

class UDAAdminSubsystem;

#if WITH_DA_ADMIN
namespace DAAdminCommands
{
	/** Binds a server handler to every built-in command. Called once by UDAAdminSubsystem::Initialize. */
	void BindAll(FDAAdminCommandRegistry& Registry, UDAAdminSubsystem& Subsystem);
}

namespace DAAdminDebugViews
{
	/** Read-only views. Each fills Reply and returns false (with a line saying why) when it has nothing to show. */
	void BindAll(FDAAdminCommandRegistry& Registry, UDAAdminSubsystem& Subsystem);
}
#endif
