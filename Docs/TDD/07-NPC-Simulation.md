# NPC Simulation

[← Items and Inventory](06-Items-and-Inventory.md) | [TDD Overview](00-Overview.md)

The server-side living world in the `DASimulation` module. Every NPC exists as a plain record that the
server steps forward at a fixed rate, whether or not a player is anywhere near it. NPCs eat, rest and work
with the same item definitions, recipes and inventory rules as players, so they produce and consume in the
same economy.

This is the first slice: needs, eating, resting, crafting, permanent death, and the clock. Memories,
rumour, families and markets come next (see the end of this page).

## Why a separate module

`DASimulation` depends on `DAGameplay` for `FDAInventory`, `FDAItemCatalog` and the item and recipe
definitions, and on nothing else of ours.

- **Ownership and compile times.** The simulation will grow large (memories, rumour, families, markets).
  Keeping it out of `DAGameplay` means GAS, combat and player inventory changes don't rebuild it, and the
  reverse.
- **Dependency direction.** The simulation needs items, but player gameplay must not need the simulation.
  A separate module makes that a build error instead of a code-review rule.
- **No GAS or characters.** The core runs without actors or ability systems, and the module's dependencies
  say so.
- **Parallel work.** Equipment, Tether slots and stamina combat are being built in `DAGameplay` at the same
  time. A new module keeps this change out of their files.

The cost is one more entry in `DA.uproject` and in each `*.Target.cs`.

## Pieces

| Type | File | What it is |
|------|------|------------|
| `FDANpcId` | `Public/DANpcTypes.h` | Stable NPC ID (int64, never reused, 0 = none). Saves, family links, memories and rumours store this. |
| `FDANpcRecord` | `Public/DANpcTypes.h` | One NPC as plain data: archetype, name, home region and location, needs, `FDAInventory`, current action, alive/dead, death cause and time, family links, memories. |
| `UDANpcArchetype` | `Public/DANpcArchetype.h` | Primary data asset (`DANpcArchetype`): need decay rates and thresholds, rest recovery, starvation rule, what it eats, which shared recipes it works on, inventory size, starting items. |
| `FDASimClock` | `Public/DASimClock.h` | Turns real time into fixed steps at the sim-time ratio. Plain C++. |
| `FDANpcSimulation` | `Public/DANpcSimulation.h` | All NPC records and the rules. Plain C++, deterministic, no UObject glue. |
| `UDANpcSimulationSubsystem` | `Public/DANpcSimulationSubsystem.h` | Tickable world subsystem that owns the simulation on the server, loads archetypes and feeds it steps. |
| `UDASimulationSettings` | `Public/DASimulationSettings.h` | Project Settings > Game > DarkAge Simulation: time ratio, step length, max steps per frame, on/off. |

The rules live in `FDANpcSimulation` and `FDASimClock`, which take everything they read (item catalog,
archetype lookup, time ratio) as arguments. The subsystem only wires them to the engine. That split is what
makes the rules testable without a world.

## Time

- **Ratio.** `TimeRatio` sim seconds pass per real second. The default is 4, so a sim day lasts six real hours.
- **Fixed steps.** The clock gathers sim time and releases it in steps of exactly `StepSimSeconds` (default
  60). The simulation never sees a variable delta, so the same inputs always give the same world.
- **Hitches.** At most `MaxStepsPerFrame` steps (default 8) run in one server frame. Time past that is dropped
  and counted, so after a hitch the world runs a little behind instead of freezing the server catching up.
- **Crafting time.** A recipe's `CraftSeconds` is real time, as for players. In sim time an NPC craft takes
  `CraftSeconds × TimeRatio × WorkTimeMultiplier`, so at multiplier 1 an NPC crafts at the same real-world
  pace as a player.

## One step, per living NPC

NPCs are processed in ID order. Dead NPCs are skipped entirely.

1. **Needs decay** at the archetype's per-sim-hour rates (Hunger, Rest, Safety, each 0..1).
2. **The current action moves on.** Resting recovers Rest and Safety and stops once both reach `RestUntil`.
   Working counts down; when it ends, the recipe is crafted through `FDAInventory::Craft`, which checks the
   inputs again and is all or nothing. If the inputs are gone or the outputs don't fit, nothing changes and a
   `CraftFailed` event is raised.
3. **Eating.** For each need below its `ActBelow` threshold, the NPC eats one item from its inventory that the
   archetype lists for that need, in the archetype's order of preference. Eating is instant and happens on top
   of any action.
4. **Starvation.** If Hunger is still at 0, the starving timer grows. When it passes
   `StarvationDeathSimHours`, the NPC dies. This is off (0) by default so a missing food chain can't empty a
   town; turn it on per archetype once the economy can feed them.
5. **Choosing.** An idle NPC rests if Rest or Safety is below its threshold. Otherwise it starts the first
   recipe in its `WorkRecipes` list that it has the inputs for. Otherwise it stays idle.

Each of these raises an `FDANpcEvent` (Ate, StartedResting, FinishedResting, StartedWork, Crafted,
CraftFailed, Died). The subsystem broadcasts them through `OnNpcEvent`. Later they will feed memories and rumour.

Safety has no threat model yet. It decays at its archetype rate (0 by default) and recovers by resting at home.

## Death is permanent

- `KillNpc` and starvation are the only ways to die. Nothing in the simulation sets `bAlive` back to true,
  and there is no revive function.
- A dead record is kept with its ID, cause and time of death, so family links, memories and rumours can still
  point at it. IDs are never reused.
- Dead NPCs don't decay, eat, work or raise events, aren't offered for actor spawning, and their inventory is
  not reachable through the living-NPC inventory API. Looting the dead will be its own explicit server API.

## Authority

- The subsystem is created in every game world but only runs where the net mode is not `NM_Client`. On a
  client it never ticks and every call is refused.
- No RPC reaches the simulation. Items enter or leave an NPC's inventory only through server code calling the
  shared `FDAInventory` rules, the same ones player inventories use.

## Actors (hook only)

No actors are spawned yet. The hooks for the proxy system that will spawn stand-in actors near players:

- `GetAliveNpcsNear(Origin, Radius)`: living NPCs whose home is near a point, in ID order.
- `OnNpcEvent`: what happened, so a proxy actor can play it out (eat, start work, die).
- `FDANpcRecord::bHasProxyActor`: reserved for the proxy system to mark NPCs an actor is standing in for.
- `HomeLocation` and `HomeRegion` on each record.

The plan: a proxy subsystem checks around each player every few seconds, spawns a lightweight replicated actor
for each nearby NPC that reads its record, and despawns it when players leave. The record stays the truth;
the actor only shows it.

## Content setup

1. Make item and recipe assets as in [Items and Inventory](06-Items-and-Inventory.md).
2. Make NPC archetypes as data assets of class `DANpcArchetype` under `Content/DarkAge/NPCs/Archetypes/`.
   The asset name is the archetype ID (for example `Npc_Baker`). Don't rename shipped archetypes.
3. Fill in needs, consumables (item + need + restore amount) and work recipes.
4. In a server or standalone session, use the console:
   - `DA.Sim.AddNpc Npc_Baker 5` adds five bakers.
   - `DA.Sim.Dump` logs every NPC's needs, action and inventory.
   - `DA.Sim.Kill 3` kills NPC 3 for good.
   These are cheat commands and are compiled out of shipping builds.

## Tests

`Source/DASimulation/Private/Tests/DANpcSimulationTests.cpp`, under `DA.Simulation`. They need no world:
items, recipes and archetypes are transient objects.

| Test | Checks |
|------|--------|
| `Clock.FourToOneRatio` | 4:1 default, 15 real s = one 60 s step, partial frames add up, six real hours = one sim day, bad input ignored. |
| `Clock.CapsStepsAfterHitch` | Step cap, dropped time counted, next frame normal. |
| `Needs.DecayAtArchetypeRates` | Per-hour decay from the archetype, clamping at 0. |
| `Needs.EatsSharedItemsFromInventory` | Eats only when below threshold and only what it holds; inventory goes down. |
| `Needs.RestsAtHomeUntilRecovered` | Rests when tired and stops at `RestUntil`. |
| `Work.CraftsFromSharedRecipes` | Uses the shared recipe, `CraftSeconds × ratio` duration, inputs taken at the end, same result as a player craft. |
| `Work.CraftRechecksInputsAtTheEnd` | Inputs removed mid-craft: craft fails, inventory untouched. |
| `Death.DeadNpcsNeverAct` | No decay, eating, work, events, spawning or inventory access after death; second kill refused; IDs not reused. |
| `Death.StarvationIsPermanent` | Starves after the allowance and stays dead when conditions improve. |
| `Determinism.SameInputsSameWorld` | Two runs of 20 NPCs over 3000 steps give identical records and events. |
| `Spawn.ArchetypeSetsTheStart` | Unknown archetype refused; slots, starting items, home and family copied. |

Run them:

- Editor: Window > Test Automation, filter `DA.Simulation`.
- Command line:
  ```
  UnrealEditor-Cmd.exe "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.Simulation;Quit" -unattended -nopause -nullrhi -nosound -stdout
  ```

## Not yet, and next steps

In rough order:

1. **Save and load.** Serialize the records and `NextId` with the world save. Records are USTRUCTs, so this is
   mostly plumbing; the ID counter must persist or IDs could repeat.
2. **Memories.** Write `FDANpcMemory` entries from events an NPC witnesses or takes part in (a death in the
   family, a player robbing them, a good trade). Cap the list per NPC, fade `Strength` over sim time and forget
   the weakest.
3. **Rumour.** When NPCs in the same region meet, copy memories as rumours at reduced `Strength`, with details
   degrading at each hop (who, where, how bad). Rumours about players feed infamy and bounties.
4. **Families.** Pair NPCs, births that create new records with `Mother` and `Father` set, inheritance of a dead
   NPC's inventory, and grief memories. Ageing (`EDANpcDeathCause::OldAge`) goes with this.
5. **Markets.** Regional buy and sell orders so NPC production reaches players and NPCs buy food and inputs,
   using `FDAInventory::Exchange` for each trade.
6. **Item fragments for consumables.** Move "what this item restores" from the archetype onto the item
   definition once the equipment work in `DAGameplay` settles, so players and NPCs eat by the same data.
7. **Proxy actors** near players, as described above.
8. **Scale.** Profile at a few thousand NPCs; if a step gets expensive, spread NPCs across steps (each NPC
   steps every Nth tick with N × the time) while staying deterministic.
