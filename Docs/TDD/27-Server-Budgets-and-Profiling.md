# Server budgets and profiling

**State:** written, not yet compiled. Settings in `DAGameplay/Performance`, stress test in `DASimulation/Private/Tests/DAServerPerfTests.cpp`.

Optimise late, but measure early. Art and render tuning (LODs, draw calls, shaders, textures) waits for final content and lives in [05-Performance.md](05-Performance.md). This page is about what an MMO cannot fix at the end: how much one dedicated server spends per player and per NPC.

## Budgets

Project Settings > **DarkAge Server Budgets** (`UDAServerBudgetSettings`, `[/Script/DAGameplay.DAServerBudgetSettings]` in `DefaultGame.ini`). Nothing in it changes gameplay. `da.Perf.Budgets` on the server prints all of it next to what the NPC simulation costs right now.

| Budget | Value | Why |
|---|---|---|
| Target load | 100 players, 5000 sim NPCs, 30 Hz | One NA server at launch. 5000 NPCs is the whole world's records, not only the ones near players. |
| Server frame (game thread) | **20 ms** average | 33.3 ms is the hard ceiling at 30 Hz; 20 ms leaves room for spikes, GC and growth. |
| NPC sim step | **0.8 ms per 1000 NPCs** (4 ms at target) | A step runs every 15 real seconds at 4:1 and is spread over `StepSliceFrames` frames (10), so about 0.4 ms a frame at target. |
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
| Player net rate: refresh | `UDAPlayerNetRateSubsystem::Refresh` |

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

`DA.Perf.SlicedStepSpreadsWork` times the same world with each step split as the server splits it (`StepSliceFrames`) and fails if the mean slice is over the step budget divided by the number of frames, times the slack, or if a step takes more frames than set. It is skipped the same way as the test above.

`DA.Perf.SlicedStepMatchesWholeStep` (no timing) runs two identical worlds for 90 steps, one whole and one in odd-sized slices, with deaths and a newcomer arriving mid-step, and fails unless every record matches. `DA.Perf.PlayerStateNetRate` checks the active and idle rate rule.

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

## Sliced steps

`FDANpcSimulation::Step` still runs one whole step and is what the year tests use. The server instead calls `BeginStep` (sim time moves on, the records that exist now are queued) and then `ContinueStep(Context, N)` each frame for the next N records in ID order, with N = records / `StepSliceFrames`, rounded up. When the last slice is done, memories and gossip see the step's events, then food sharing and market visits run, as they did after a whole step.

Why the result is the same: each NPC's step reads and writes only its own record (needs, action, inventory, its own death). So running records 0 to 499 in one frame and 500 to 999 in the next gives exactly the records a single pass gives. Rules that keep it so:

- An NPC added while a step is in progress waits for the next step, as it would between whole steps.
- A save finishes the step in progress first (`FinishStepInProgress`), so a save never holds a half-stepped world and the save format is unchanged.
- A whole `Step()` on top of a half-done sliced one finishes the sliced one first; steps never overlap.
- After a hitch, up to `MaxStepsPerFrame` steps queue and run on later frames at the same slice size. Time past that is still dropped.
- Anything another system does between frames (a player kills an NPC, a farm hands out grain) lands on records already stepped or not yet stepped, exactly as it would land between two whole steps.
- **Rule for future NPC code:** a step must never read or write another NPC's record. Anything between NPCs (gossip, sharing, trade) runs after the step, on the whole world. `DA.Perf.SlicedStepMatchesWholeStep` fails if this breaks.

`StepSliceFrames = 1` brings back the old one-frame step.

## Player state rate

`ADAPlayerState` carries the ability system and fifteen components, so it is the costliest actor each player has. Its constructor still says 100 updates a second, which on a 30 Hz server meant every frame. `UDAPlayerNetRateSubsystem` (server only, `DAGameplay/Performance`) takes over once the player state appears:

- **Active, 30 Hz** (`PlayerStateActiveRate`): every frame, as before.
- **Idle, 10 Hz** (`PlayerStateIdleRate`) after 5 seconds (`PlayerStateIdleAfterSeconds`) with no ability activated, no effect added or removed and no attribute change. Stamina regenerating counts as a change, so a player in or just out of a fight stays active.
- **Waking:** the first ability, effect or attribute change after a quiet spell sets the rate back to 30 and calls `ForceNetUpdate`, so the change goes out on the next frame. Hits, heals and stamina never wait for the slow interval.
- What can wait: a change to a component outside the ability system (an inventory move, a market order, a guild list) while the player is idle can reach the client up to 100 ms later than before. Client RPCs, such as chat, are not affected.

Untick `bAdaptPlayerStateRate` to keep every player state at the active rate.

## Audit, December 2026

The server mostly does the right things already: livelihood systems run on timers, the NPC simulation is actor-free and steps every 15 s, gossip has a per-tick conversation cap and reuses scratch arrays, NPC bodies and wildlife throttle their own ticks, and ambient birds never run on a dedicated server.

### Fixed in this change (no gameplay change)

- **Hirelings copied whole NPC records to ask if they were alive.** `UDAHireSubsystem::Tick` and `GetActiveGuards` called `GetNpc`, which copies the record with its inventory, memories and family, once per contract per pass. Now a pointer lookup with the same answer (`DAHireSubsystemPerf::IsNpcAlive`).
- **NPC body relevance allocated a list per player.** `UpdateRelevance` built a new `TArray` for every viewer every 2 s. It now reuses one.
- **The whole NPC step ran in one frame** (second change, stacked on the first). A step is now spread over `StepSliceFrames` server frames (Project Settings > DarkAge Simulation, default 10): each frame runs about a tenth of the NPC records, so 5000 NPCs cost about 0.4 ms a frame for 10 frames instead of 4 ms in one. See [Sliced steps](#sliced-steps).
- **The player state was set to 100 updates a second.** On a 30 Hz server that already meant every frame. `UDAPlayerNetRateSubsystem` now sends it at 30 Hz while its ability system is busy and 10 Hz after 5 quiet seconds. See [Player state rate](#player-state-rate).

### Left for later, worst first

| Hot spot | Where | Cost now | Suggested fix |
|---|---|---|---|
| Player state components without push model | `DAPlayerState.cpp` and its components | Even at 10 Hz idle, every replicated property of fifteen components is compared each send | Push-model replication (`MARK_PROPERTY_DIRTY`) on the busiest components (inventory, equipment, skills), or Iris. A larger change touching every setter. |
| Enemy actor tick on a dedicated server | `DAEnemyCharacter.cpp:44`, `:809` | Every enemy ticks every frame only to skip a debug drawing | Disable the actor tick on dedicated servers in `BeginPlay`. Left out because PR 164 (sleeping enemies) changes the same lines. |
| Food sharing rebuilds its maps every frame that steps | `DANpcSharing.cpp:50` | A `TMap` of regions and two arrays sized to all NPCs, plus a full scan counting food | Keep scratch arrays between calls, as `FDANpcSocialSystem` does, or keep a per-region index updated when NPCs are born or die. |
| Market visits look each NPC up by ID | `DANpcSimulationSubsystem.cpp:758` | A map lookup per NPC per stepping frame though the loop already has the index | Use the record at the index directly (needs a mutable index accessor on `FDANpcSimulation`). Small. |
| Body relevance scans every NPC per player | `DANpcSimulation.cpp:541`, called from `DASimulationNpcProxySubsystem.cpp:125` | Players x NPCs distance checks every 2 s (500,000 at target) | A coarse grid by home location, built once and updated on birth and death. |
| Hire pass refreshes every online player's view | `DAHireSubsystem.cpp:373` | Players x players work per pass (each refresh searches the player array) | Refresh only players with contracts, and find the player state once. |
| Battle muster copies guard records | `DABattleSubsystem.cpp:583` | A full record copy per guard when a battle musters | Same pointer lookup as the hire fix. Rare, so low priority. |
| Weather looks regions up by scan | `DAWorldEnvironment.cpp:137` | Regions x regions per frame, tiny with 10 regions | Fine until regions grow. |
| Admin component ticks every frame | `DAAdminComponent.cpp:76` | One per player controller, only to notice a new pawn | Bind to the controller's possession event instead. |
