// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"

/**
 * DAAdmin: in-game admin commands, debug views, an admin panel and building-block helpers for development.
 *
 * WITH_DA_ADMIN is 1 in every configuration except Shipping (set in DAAdmin.Build.cs). In Shipping the module's
 * classes still compile, but the subsystem is never created, no component is added to players, no console command
 * is registered and every server entry point refuses, so a shipped client or server has no admin surface at all.
 */
#ifndef WITH_DA_ADMIN
#define WITH_DA_ADMIN 0
#endif

DECLARE_LOG_CATEGORY_EXTERN(LogDAAdmin, Log, All);
