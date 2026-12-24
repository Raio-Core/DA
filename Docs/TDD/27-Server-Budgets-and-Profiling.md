# Server budgets and profiling

**State:** written, not yet compiled. Settings in `DAGameplay/Performance`, stress test in `DASimulation/Private/Tests/DAServerPerfTests.cpp`.

Optimise late, but measure early. Art and render tuning (LODs, draw calls, shaders, textures) waits for final content and lives in [05-Performance.md](05-Performance.md). This page is about what an MMO cannot fix at the end: how much one dedicated server spends per player and per NPC.

## Budgets

Project Settings > **DarkAge Server Budgets** (`UDAServerBudgetSettings`, `[/Script/DAGameplay.DAServerBudgetSettings]` in `DefaultGame.ini`). Nothing in it changes gameplay. `da.Perf.Budgets` on the server prints all of it next to what the NPC simulation costs right now.

| Budget | Value | Why |
|---|---|---|
| Target load | 100 players, 5000 sim NPCs, 30 Hz | One NA server at launch. 5000 NPCs is the whole world's records, not only the ones near players. |
| Server frame (game thread) | **20 ms** average | 33.3 ms is the hard ceiling at 30 Hz; 20 ms leaves room for spikes, GC and growth. |
| NPC sim step | **0.8 ms per 1000 NPCs** (4 ms at target) | A step runs every 15 real seconds at 4:1, so this is a spike, not a steady cost. After a hitch up to 8 steps run in one frame. |
| NPC sim frame warning | **8 ms** | Past this the server logs a warning (once a minute) with the NPC count and step time. |
| NPC body relevance check | 0.5 ms | Runs every 2 s: who is near which player, spawn and despawn of up to 50 bodies. |
| Livelihood pass | 2 ms each | Farms, hirelings, perishables, battles. All run on timers, not every frame. |
| Autosave hitch | 50 ms | Gathering and writing the world sections on the game thread. |
| Replication | 8 KB/s per player average, 16 KB/s peak | Keeps 100 players near 6.4 Mbit/s out. Peak is a siege or a big fight. |

The budgets are rough on purpose. Tighten a number once a real measurement shows the headroom, and loosen one only with a reason written here.

## Measuring

### Stat scopes

Every main server system is timed under one stat group, `STATGROUP_DAServer` (`Performance/DAServerStats.h`):

| Scope | Where |
|---|---|
| NPC sim: frame, steps, memories and gossip, food sharing, market visits, event broadcast | `UDANpcSimulationSubsystem::Tick` |
| NPC bodies: relevance check | `UDASimulationNpcProxySubsystem::UpdateRelevance` |
| World time and weather: tick | `ADAWorldEnvironment::Tick` (authority part) |
| Farms, Hire, Perishables, Battles: pass | each subsystem's timer callback |
| Persistence: save | `UDAPersistenceSubsystem::SaveNow` |

New server code that loops over NPCs, items or players gets a scope too:

```cpp
#include "Performance/DAServerStats.h"
DECLARE_CYCLE_STAT(TEXT("My system: pass"), STAT_DAMySystemPass, STATGROUP_DAServer);

void UDAMySystem::RunPass()
{
	DA_SERVER_SCOPE(STAT_DAMySystemPass, MySystemPass);
	...
}
```

Start the stat name with the system (`STAT_DAMySystem...`) so two files in one unity build never clash.

### Stress test

`DA.Perf.ServerSimBudget` builds a world of baker villages (default 2000 NPCs in villages of 50, with families, a crime per village and a few deaths), runs 10 warm-up steps, then times 120 server steps exactly as the subsystem runs them: step, memories and gossip, food sharing. It fails if the mean step is over the budget times `PerfTestSlack` (1.5, because the test machine is also running the editor). It logs the mean, the 95th percentile, the worst step and the cost scaled to the target NPC count. It takes a few seconds, so it runs in the normal `DA.` pass.

`DA.Perf.BudgetsAreConsistent` checks that the budgets themselves add up (frame budget under the tick ceiling, a step at the target count under the warning, and so on). It does no timing and always runs.

To skip the timed test: `-DANoPerfTests` on the command line for one run, or untick **Run Perf Tests** in the settings. A skipped test passes and says so. Debug builds always skip it. `PerfTestNpcs` and `PerfTestSteps` change its size; the budget scales with the NPC count.

The villages are synthetic: one archetype, one recipe. The `DA.Simulation.WorldYear` tests run the real founded map and log their wall time, which is the better number for "is the real world getting slower".

## Profiling pass (every few weeks)

Do this on a **Development** dedicated server, not in the editor. 20 minutes is enough.

1. Build and start the server: `scripts\package-server.ps1`, then `scripts\host-server.ps1` (see [Dedicated-Server.md](../Dedicated-Server.md)). For Insights add `-trace=default,stats,net -NetTrace=1 -statnamedevents -tracefile` to the server's command line (`-tracefile` writes the `.utrace` to `Saved/Profiling`; leave it out to stream to a running Insights).
2. Join with two or three clients and add load: `DA.Sim.AddNpc <Archetype> <Count>` until the sim holds the target NPC count. Walk players into a town and into a fight.
3. Quick look in the server console (or from a client with admin: `serverexec "<command>"`):
   - `da.Perf.Budgets`: budgets and the NPC sim's current cost.
   - `stat DAServer`: every DarkAge scope, live.
   - `stat unit` and `stat game`: whole frame and engine tick groups.
   - `stat net`: bytes in and out, actors replicated per frame.
4. Record: `csvprofile start`, play for 5 minutes, `csvprofile stop`. The CSV lands in `Saved/Profiling/CSV` with a `DAServer` column per scope. Compare it with the last pass.
5. Deep look: open the `.utrace` from `Saved/Profiling` (or the live session) in **Unreal Insights** (`Engine/Binaries/Win64/UnrealInsights.exe`). Timing Insights shows each `DAServer` scope per frame; Networking Insights shows bytes per actor and property.
6. Write down: server frame average and worst, NPC step mean, bytes per player in town and in a fight, and anything over budget. A number over budget gets an issue with the scope name and the capture.

## Audit, December 2026

The server mostly does the right things already: livelihood systems run on timers, the NPC simulation is actor-free and steps every 15 s, gossip has a per-tick conversation cap and reuses scratch arrays, NPC bodies and wildlife throttle their own ticks, and ambient birds never run on a dedicated server.

### Fixed in this change (no gameplay change)

- **Hirelings copied whole NPC records to ask if they were alive.** `UDAHireSubsystem::Tick` and `GetActiveGuards` called `GetNpc`, which copies the record with its inventory, memories and family, once per contract per pass. Now a pointer lookup with the same answer (`DAHireSubsystemPerf::IsNpcAlive`).
- **NPC body relevance allocated a list per player.** `UpdateRelevance` built a new `TArray` for every viewer every 2 s. It now reuses one.

### Left for later, worst first

| Hot spot | Where | Cost now | Suggested fix |
|---|---|---|---|
| The whole NPC step runs in one frame | `DANpcSimulationSubsystem.cpp:301` (`Simulation.Step`) | O(NPCs) every 15 s; ~4 ms at target, up to 8x after a hitch | Time-slice: step a fixed share of NPCs each frame. Needs care, because events, gossip and determinism assume one pass. Do it when the stress test or a live capture says the spike hurts. |
| Player state replicates at 100 Hz | `DAPlayerState.cpp:25` | Every component on the player state (inventory, bank, market, guild, party, quests...) is compared up to 100 times a second per player | Turn on push-model replication for the big components, or move to Iris, then lower the frequency. Measure with Networking Insights first: GAS needs fast updates for the ASC. |
| Enemy actor tick on a dedicated server | `DAEnemyCharacter.cpp:44`, `:809` | Every enemy ticks every frame only to skip a debug drawing | Disable the actor tick on dedicated servers in `BeginPlay`. Left out because PR 164 (sleeping enemies) changes the same lines. |
| Food sharing rebuilds its maps every frame that steps | `DANpcSharing.cpp:50` | A `TMap` of regions and two arrays sized to all NPCs, plus a full scan counting food | Keep scratch arrays between calls, as `FDANpcSocialSystem` does, or keep a per-region index updated when NPCs are born or die. |
| Market visits look each NPC up by ID | `DANpcSimulationSubsystem.cpp:758` | A map lookup per NPC per stepping frame though the loop already has the index | Use the record at the index directly (needs a mutable index accessor on `FDANpcSimulation`). Small. |
| Body relevance scans every NPC per player | `DANpcSimulation.cpp:541`, called from `DASimulationNpcProxySubsystem.cpp:125` | Players x NPCs distance checks every 2 s (500,000 at target) | A coarse grid by home location, built once and updated on birth and death. |
| Hire pass refreshes every online player's view | `DAHireSubsystem.cpp:373` | Players x players work per pass (each refresh searches the player array) | Refresh only players with contracts, and find the player state once. |
| Battle muster copies guard records | `DABattleSubsystem.cpp:583` | A full record copy per guard when a battle musters | Same pointer lookup as the hire fix. Rare, so low priority. |
| Weather looks regions up by scan | `DAWorldEnvironment.cpp:137` | Regions x regions per frame, tiny with 10 regions | Fine until regions grow. |
| Admin component ticks every frame | `DAAdminComponent.cpp:76` | One per player controller, only to notice a new pawn | Bind to the controller's possession event instead. |
