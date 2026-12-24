// Copyright Raioix & Raiocore. All Rights Reserved 2026.

#pragma once

#include "CoreMinimal.h"
#include "ProfilingDebugging/CsvProfiler.h"
#include "Stats/Stats.h"

/**
 * One place to see what the server spends its frame on. See Docs/TDD/27-Server-Budgets-and-Profiling.md.
 *
 * - `stat DAServer` in the server console (or `serverexec "stat DAServer"` from a client with admin) shows every scope.
 * - `csvprofile start` / `csvprofile stop` records them to Saved/Profiling/CSV under the DAServer category.
 * - Unreal Insights picks them up as CPU timing events (stat scopes are traced when -statnamedevents or -trace=cpu,stats).
 *
 * Use DA_SERVER_SCOPE in server-side code only. Each .cpp declares its own stats with DECLARE_CYCLE_STAT and a name
 * that starts with its system (STAT_DANpcSim..., STAT_DAHire...) so two files in one unity build never clash.
 */
DECLARE_STATS_GROUP(TEXT("DarkAge Server"), STATGROUP_DAServer, STATCAT_Advanced);

CSV_DECLARE_CATEGORY_MODULE_EXTERN(DAGAMEPLAY_API, DAServer);

/** Times the rest of the enclosing block in `stat DAServer` and, when the CSV profiler runs, in its DAServer category. */
#define DA_SERVER_SCOPE(StatId, CsvName) \
	SCOPE_CYCLE_COUNTER(StatId); \
	CSV_SCOPED_TIMING_STAT(DAServer, CsvName)
