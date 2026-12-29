# Server Performance and Budgets

DarkAge aims at one server holding 100 players and 5000 simulated NPCs. This page covers the stated budgets, how to see what each server system costs, the tests that guard them, and the ways the game keeps work down: NPC steps spread over frames, a player state update rate that follows activity, sleeping far-off actors, enemies that appear only when someone comes near, cheaper scenery and minimap pictures, and graphics presets on the client. The design and the audit are in [TDD 27: Server Budgets and Profiling](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/27-Server-Budgets-and-Profiling.md) and [TDD 05: Performance](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/05-Performance.md).

---

## Budgets

Project Settings > DarkAge Server Budgets (`UDAServerBudgetSettings`, `DAServerBudgetSettings.h`). These are rough targets, not limits the game enforces:

| Field | Default | Meaning |
|---|---|---|
| `TargetPlayers` | 100 | Players on one server |
| `TargetSimNpcs` | 5000 | Simulated NPCs |
| `ServerTickRate` | 30 | Server frames a second |
| `ServerFrameBudgetMs` | 20 | Whole server frame |
| `NpcSimStepMsPer1000Npcs` | 0.8 | NPC simulation step cost per 1000 NPCs |
| `NpcSimFrameWarnMs` | 8 | One frame of NPC simulation past this logs a warning (at most once a minute) |
| `NpcBodyRelevanceMs` | 0.5 | Deciding which NPC bodies each player sees |
| `LivelihoodPassMs` | 2 | Farm, hire, perishables and battle passes |
| `AutosaveHitchMs` | 50 | A world save |
| `ReplicationBytesPerSecondPerPlayer` | 8000 | Network sent to each player, usual |
| `ReplicationPeakBytesPerSecondPerPlayer` | 16000 | Network sent to each player, at peaks |

`da.Perf.Budgets` prints the budgets next to the simulation's measured step cost.

---

## Seeing the cost

`DAGameplay/Performance/DAServerStats.h` adds the `DAServer` stat group, a `DAServer` CSV category and the `DA_SERVER_SCOPE` macro. Scopes cover the NPC simulation tick (steps, gossip, food sharing, market visits, events), NPC body relevance, world time and weather, the farm, hire, perishables and battle passes, and world saves. Use `stat DAServer`, a CSV capture or Unreal Insights.

---

## Keeping work down

### NPC steps spread over frames

Each NPC world step runs over `StepSliceFrames` server frames (DarkAge Simulation, default 10; 1 is the old all-at-once behaviour), with exactly the same results: a step queues the NPCs that exist when it begins and runs them in ID order. Memories, gossip, food sharing and market visits run after the last slice. A save finishes the step in progress first. The rule this depends on: an NPC's step must never touch another NPC's record.

### Player state update rate

`UDAPlayerNetRateSubsystem` (server) sends a player's state every frame while their abilities are busy and less often when they are quiet (`bAdaptPlayerStateRate`; `PlayerStateActiveRate` 30, `PlayerStateIdleRate` 10, after `PlayerStateIdleAfterSeconds` 5). The first change after a quiet spell goes out on the next frame. A bag or market change made while idle can arrive up to 100 ms later.

### Sleeping, spawning on approach, scenery, sun and minimap

Project Settings > DarkAge Performance (`DAPerformanceSettings.h`):

| Group | Defaults | What it does |
|---|---|---|
| Enemies and wild animals | sleep past 140 m from every player, wake within 125 m, stay awake 15 s after being hurt | Sleeping actors don't move, animate, think or send network updates |
| Town animals | sleep past 100 m, wake within 95 m, collision off while asleep | Placed horses, pigs and rats |
| Scenery | ground cover drawn up to 200 m without shadows, still shadows, wind up to 80 m | Cheaper scenery |
| Enemy regions | spawn when a player is within 250 m, 2 a frame, removed 30 s after everyone leaves | Enemies exist only near players |
| Sun | turns in 0.25 degree steps; only the weather driver turns it | Fewer shadow updates |
| Minimap picture | only when the view changed, at most every 0.3 s while walking | Cheaper minimap ground view |

### Graphics presets (client)

`DAGraphicsPresets.h` and `UDAGraphicsSubsystem` (module `DAUI`): presets from lightest to heaviest set every quality group, the render scale and the upscaler (TSR by default, FSR where AMD's plugin is in the project). A preset can be picked for the computer the first time the game starts. The VRAM and streaming limits for 8 GB cards are in `Config/DefaultScalability.ini`, `Config/DefaultDeviceProfiles.ini` and `Config/DefaultEngine.ini`.

---

## Anti-cheat groundwork

`UDAAntiCheatSubsystem` (server, Project Settings > DarkAge Anti-Cheat) has stub checks that always allow, a fixed-size report ring and a slot for a third-party anti-cheat plugin. The places that will call the checks are marked `TODO(AntiCheat)` in the code. Design: [TDD 19: Anti-Cheat](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/19-AntiCheat.md).

---

## Tests

- `DA.Perf.ServerSimBudget`: 2000 NPCs in villages of 50, 120 timed steps; fails the normal `DA.` run if the simulation is too slow (with `PerfTestSlack` 1.5). Skip it with `-DANoPerfTests` or `bRunPerfTests`; Debug builds skip it.
- `DA.Perf.BudgetsAreConsistent`, `DA.Perf.SlicedStepMatchesWholeStep`, `DA.Perf.SlicedStepSpreadsWork`, `DA.Perf.PlayerStateNetRate`.
- `DA.Gameplay.Performance` (`Sleep`, `TownAnimalSleep`, `GroundCover`, `SunSteps`, `MinimapPicture`) and `DA.Gameplay.AntiCheat`.

---

## Known gaps and open work

- Nothing has been measured with 100 players and 5000 NPCs yet; the budgets are targets.
- Enemies still tick every frame on a dedicated server only to skip a debug drawing; TDD 27 lists the fix (turn the tick off on servers).
- World Partition streaming (`scripts/partition-world.ps1`) has not been run on the current map ([World Map and Terrain](World-Map-and-Terrain)).
- Anti-cheat checks are stubs and nothing calls them yet.

---

## Related pages

- [Networking and Server Authority](Networking-and-Server-Authority)
- [NPC Simulation](NPC-Simulation)
- [Dedicated Server and Hosting](Dedicated-Server-and-Hosting)
- [UI, HUD and Minimap](UI-HUD-and-Minimap)
- [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)
