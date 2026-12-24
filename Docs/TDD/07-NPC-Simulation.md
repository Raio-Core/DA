# NPC Simulation

[← Items and Inventory](06-Items-and-Inventory.md) | [TDD Overview](00-Overview.md)

The server-side living world in the `DASimulation` module. Every NPC exists as a plain record that the
server steps forward at a fixed rate, whether or not a player is anywhere near it. NPCs eat, rest and work
with the same item definitions, recipes and inventory rules as players, so they produce and consume in the
same economy.

So far: needs, eating, resting, crafting, permanent death, the clock, and NPC memories, family links and
rumour. Markets and the rest come next (see the end of this page).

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
| `UDASimulationSettings` | `Public/DASimulationSettings.h` | Project Settings > Game > DarkAge Simulation: time ratio, step length, max steps per frame, on/off, memory and rumour tuning. |
| `FDAPersonRef`, `FDANpcFact`, `FDANpcMemory`, `FDANpcFamily` | `Public/DANpcTypes.h` | Who (an NPC or a player, by persistent ID), what happened, one NPC's memory of it, and family links. |
| `FDANpcMemoryBank` | `Public/DANpcMemory.h` | Rules for one NPC's memory list: remember and merge, fade, evict, retell with detail loss. Plain C++. |
| `FDANpcSocialSystem` | `Public/DANpcSocial.h` | Turns incidents and deaths into memories, runs gossip between NPCs, and answers "what does this region believe about this player". Plain C++. |
| `FDASimRandom` | `Public/DASimRandom.h` | SplitMix64 generator, seeded per decision, so rumour distortion is the same on every platform. |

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
   recipe in its `WorkRecipes` list that it has the inputs for. Otherwise, during its shift (`bWorksShifts`,
   `ShiftStartHour`..`ShiftEndHour` on the world clock, default 07:00 to 18:00, soldiers 06:00 to 20:00; a start
   after the end wraps midnight), it works its trade in blocks of `ShiftBlockSimHours` (cut to end with the shift):
   `Working` with no recipe, which makes nothing but sends its body to its work spot. Otherwise it stays idle.
   Crafting always comes first, at any hour. The world-clock hour comes from `FDANpcSimContext::HourAt`
   (`CalendarOffsetSeconds` = the world time rules' start hour and day plus the world clock's lead over sim time), so
   shifts follow the same sun players see; see TDD 11 "One clock for the sky and the NPCs".

Preset crafters start with a day or so of materials (carpenter 6 logs and 3 bones, smith 8 iron ore, tanner 6 hides,
cook 6 raw meat and 2 salt); after that they buy inputs at the market or post work orders like anyone.

Each of these raises an `FDANpcEvent` (Ate, StartedResting, FinishedResting, StartedWork, Crafted,
CraftFailed, FinishedShift, Died). The subsystem broadcasts them through `OnNpcEvent`, and the social system turns each Died
event into memories (see below).

Safety has no threat model yet. It decays at its archetype rate (0 by default) and recovers by resting at home.

## Daily routines

What an NPC does hour by hour: sleep, work at their trade, eat at home or the tavern, pray, go to town events. Rules are
data in Project Settings > DarkAge NPCs (`UDANpcRoutineSettings`, `FDANpcRoutineRules` in `Public/DANpcRoutine.h`),
read every step, so an edit shows in a running game at once. `bEnabled` off brings back shifts and resting when tired.

**Sun-hour grid.** A routine is 24 entries, one per hour. The grid follows the sun: grid hour 6 is sunrise and 18 is
sunset whatever the season (`GridSunriseHour`, `GridSunsetHour`), so working days are long in summer and short in
winter. `SunFollow` 0 makes them plain clock hours. A world day is six real hours at 4:1. It reads the world clock, so
with a separate sky clock (`SkyDayRealSeconds` above 0) hours no longer match the drawn sun.

**Who follows what**, first match wins:
1. a routine set in play (`SetNpcRoutine`, `DA.Sim.Routine <NpcId> <RoutineId>`, or `RoutineId` on a settlement's role),
   saved in world section `DANpcRoutines`;
2. `NpcOverrides`, by NPC ID or full name;
3. `RoutineId` on the archetype;
4. `Presets`: faction and trade together, then trade, then faction;
5. `DefaultRoutineId`.

Shipped: `Townsfolk` (default), `Farmhand` (farmers, labourers), `Watch` (soldiers), `Devout` (Order of the Ashen Bell),
`Sellsword` (Coinsworn Companies), and `NightWatch`, which nobody has until it is given to them.

**Conflicts.** `PriorityOrder`, top wins: Festival, Pray, meals, Work, Sleep, Tavern, Free. So a feast draws people from
work, and a night shift keeps them from bed. An archetype's shift hours replace the grid's Work hours unless the
routine's `bUseShiftHours` is off. An NPC below `ExhaustedBelow` Rest goes home whatever the hour.

**Town events** (`Events`): every N days from a first day, with hours, share of people who come, faction, region and
exempt trades. Shipped: a season feast every 24 days and seventh-day prayers.

**In the simulation.** `FDANpcRecord::Activity` is worked out each step and never saved. Sleep means `Resting`, Work
means crafting or a shift block, everything else is `Idle` with the body sent to the right place. A craft on the bench is
always finished. Mealtimes let an NPC eat before it is hungry, but only what fits, so a town eats no more than before.
Farm jobs go only to those working or on their own time (`IsFreeForJobs`), unless hungry.

**Detail tiers.** Every NPC with a record (Simulated) follows its routine; bodies near players (Acted) walk it.
`FDANpcRoutineRules::Resolve` is a pure function of rules, NPC and time, so Dormant and Statistical NPCs can be placed
with one call when those tiers exist.

Not yet: shops keep their own clock hours, market orders still go in overnight, and events change where people are but
nothing else (no stalls, music or prices).

## Death is permanent

- `KillNpc` and starvation are the only ways to die. Nothing in the simulation sets `bAlive` back to true,
  and there is no revive function.
- A dead record is kept with its ID, cause and time of death, so family links, memories and rumours can still
  point at it. IDs are never reused.
- Dead NPCs don't decay, eat, work or raise events, aren't offered for actor spawning, and their inventory is
  not reachable through the living-NPC inventory API. Looting the dead will be its own explicit server API.

## Memories, families and rumour

### What a memory is

An `FDANpcFact` is something that happened: a kind (Died, Killed, Assaulted, Robbed, Helped, Traded), who did it
(`Actor`) and to whom (`Target`), each an `FDAPersonRef` holding an NPC ID or a player's persistent ID, plus region,
location, sim time and severity. Each fact gets a `FactId` when it's reported. Every copy of the story keeps that
ID however garbled it gets, so an NPC never holds two memories of the same event.

An `FDANpcMemory` is one NPC's version of a fact:

- **Source**: Witnessed, Involved, Family (told of a relative's death), or Rumour. The first three are first-hand.
- **Hops**: 0 for first-hand, then +1 each retelling. `ToldBy` is the NPC it last came from.
- **Confidence** (how sure they are, 0 to 1). First-hand is 1. Rumours lose a share each hop and never pass
  `MaxRumourConfidence` (0.9), however many people repeat them.
- **Salience** (how much it matters to them, 0 to 1). It fades over sim time with a half-life: 14 sim days for
  first-hand, 3 for rumours. Below `ForgetBelowSalience` it's forgotten.
- **Which details they know**: `bKnowsActor`, `bKnowsTarget`, `bKnowsRegion`, `bKnowsLocation`, `bKnowsSeverity`.
  A lost detail is cleared, not kept hidden, so it can't leak back. `TimeUncertaintySeconds` grows each hop.
- **bDistorted**: the story was made worse in the telling at some point.

### Bounded memory

Each NPC keeps at most `Capacity` memories (24 by default). When full, a new memory replaces the least salient
one, and only if it's stronger; ties go to the older memory, then the lower `FactId`, so it's deterministic.
Hearing the same story again merges into the existing memory:

- A rumour of something you saw yourself changes nothing.
- Seeing something you'd only heard about replaces the rumour.
- Two first-hand views (a widow who also saw the killing) keep every detail either one has.
- Two rumours corroborate (confidence and salience go up) only if the new teller is a different NPC and at
  least as close to the event in hops. That stops a story going round a loop of NPCs from growing more
  believable each lap. Each memory remembers only one teller, so several tellers taking turns can still push a rumour
  up, but never past `MaxRumourConfidence`.

### Who remembers what

- `ReportIncident(Fact)` (subsystem: `ReportIncident`, later called by combat and theft code) gives the fact an
  ID. Living NPCs in the same region whose home is within `WitnessRadiusCm` of the location remember it as
  Witnessed, nearest first, up to `MaxWitnessesPerIncident`. Living NPCs named as actor or target remember it as
  Involved. Witnessing uses home locations until proxy actors give NPCs real positions.
- When an NPC dies, `HandleEvents` reports it as Killed (if a killer was given) or Died, at the place of death,
  and every living relative gets a Family memory: they know who died, but not who did it or where, unless they
  also witnessed it.
- `KillNpcBy(NpcId, Killer, Location, Cause)` records the killer. Plain `KillNpc` still works.

### Families

`FDANpcFamily` holds up to two parents, a spouse, former spouses, children and explicit siblings, all by NPC ID.
Links are made only through `LinkParentChild`, `LinkSpouses` and `LinkSiblings` (or the spawn params, which call
them), and always both ways. They refuse: linking to yourself or an unknown NPC, a third parent, a loop of
ancestry, a link where any kinship already exists (so no marrying a parent, child or sibling), and marrying
while either has a living spouse. NPCs who share a parent count as siblings without an explicit link.

Death changes no links. A dead NPC's record keeps its family, so relatives remember them and `GetKinship` still
answers. When a widow remarries, the dead spouse moves to her `FormerSpouses`; the dead NPC's own record is never
touched. Births, inheritance and ageing are later work.

### Rumour

Every `GossipIntervalSimMinutes` (60 sim minutes, so every 15 real minutes at 4:1) the social system runs one
gossip tick:

1. Every living NPC's memories fade by the time since the last tick.
2. Speakers take turns in ID order, starting after the last speaker of the previous tick, up to
   `MaxConversationsPerTick` conversations (and `ConversationsPerNpc` each). Each picks a living listener in the
   same home region: a relative with `FamilyConversationChance`, otherwise anyone there.
3. The speaker tells up to `StoriesPerConversation` of their most salient memories that are sure enough, salient
   enough and off cooldown (`RetellCooldownSimHours`). The listener's copy has one more hop, less confidence and
   salience, and each detail may be dropped (who did it, to whom, where, how bad). Location drifts up to
   `LocationBlurPerHopCm`, time up to `TimeBlurPerHopSimHours`, and severity may grow. With `DistortionChance` the
   story gets worse: an assault becomes a killing, a robbery an assault, otherwise it's exaggerated. Distortion
   never changes who did it, so rumour can't frame an innocent player.
4. A listener who is related to the victim or culprit gets a salience bonus.

Dead NPCs neither tell nor hear. Rumour stays in its region for now; travellers and market towns can carry it
across later.

### Determinism

Gossip uses `FDASimRandom`, never `FMath::Rand` or `FRandomStream`. Each conversation seeds its own generator
from the world seed (`Seed` in settings), the gossip tick number, the speaker's ID and the conversation number,
and every retelling rolls all its dice in a fixed order. NPCs are visited in ID order and records are never
removed, so the same world, seed and inputs give the same memories on every run and platform.

### The query hook for infamy and bounties

`GetBeliefsAbout(Region, Player, Role, MinConfidence)` (plain C++: `FDANpcSocialSystem::QueryBeliefs`) returns an
`FDAPersonBeliefs`: how many living NPCs live in the region, how many believe something about that person, and
per story the believed kind, believers, mean and max confidence, mean severity and how many saw it themselves.
Stories are grouped by `FactId` and believed kind, so a distorted "killing" shows apart from the true "assault".
`CountFacts(Kind, MinMeanConfidence, MinBelievers)` and `GetShareBelieving()` are there for infamy rules to use.
Nothing uses it yet.

### Cost per tick

- Fading: alive NPCs × `Capacity` memory updates per gossip tick (5,000 NPCs × 24 = 120,000 multiplies), with two
  `Pow` calls per NPC, once every 15 real minutes.
- Talking: at most `MaxConversationsPerTick` (2,000) × `StoriesPerConversation` (2) retellings, each a scan of
  the listener's memories (≤ `Capacity`). About 100,000 small operations at most, per gossip tick.
- The subsystem runs at most one gossip tick per sim step, so a hitch never stacks them.
- `QueryBeliefs`: one pass over all records plus the region's memories. Cache the answer if a caller needs it
  often.

Budget: one gossip tick under 5 ms of server time at 5,000 NPCs, once every 15 real minutes. A stand-in build
(plain g++ -O2, not Unreal) measured about 5 ms per tick at 5,000 NPCs across five regions with every NPC's memory
full, and about 0.5 ms per belief query. Profile it in the real server build. If it's too slow, lower
`MaxConversationsPerTick` or spread fading and talking across steps; both keep it deterministic.

### Saving

Memories and family links live on the records. When world saving lands, also save the social system's
`NextFactId` (or fact IDs could repeat), `PendingGossipSeconds`, `GossipTicks` and `LastSpeakerId`.

The `DANpcSim` world section is version 3, which adds the maker's marks on what NPCs carry. Version 1 has the bytes of version 2 but was written before archetypes gave NPCs
their `StartingItems` at spawn; loading one tops every living NPC up to its archetype's starting items once
(`FDANpcSimulation::TopUpStartingItems`), and the next save is the current version. Test: `DA.Simulation.Persistence.OldSavesGetStartingItems`.

## Authority

- The subsystem is created in every game world but only runs where the net mode is not `NM_Client`. On a
  client it never ticks and every call is refused.
- No RPC reaches the simulation. Items enter or leave an NPC's inventory only through server code calling the
  shared `FDAInventory` rules, the same ones player inventories use.

## Market trading

NPCs trade on their home region's market through `FDANpcTrader` (plain C++, no actors), by the same rules as
players: escrow, fees, tax and limits. Their coin is `FDANpcRecord::Coins`; a trade only moves coin and goods that
already exist. Off unless `bNpcTradingEnabled` is set in Project Settings and the archetype's `TradePolicy.bTrades`.

Two ways to tell an archetype what to trade, which can be mixed:

- **Fixed goods** (`TradePolicy.Goods`): per item, a stock to keep, a stock to buy up to and a price band.
- **Trading for needs** (`TradePolicy.bTradeForNeeds`), worked out each visit by `FDANpcTrader::BuildNeedGoods`:
  - Demand: the preferred food for each need, enough for `FoodStockSimHours` (less the other food it holds), and
    inputs for `CraftsToStock` crafts of each work recipe. Food or inputs it makes itself are kept, not bought,
    unless it is hungry with nothing to eat; then it buys food and pays up to `HungryBuyPercent`.
  - Supply: everything else it holds or has listed, so crafted goods, harvests and loot all reach the market,
    above `KeepOtherItems`. `StartingItems` are kept as its kit. Anything it crafts is never listed under the
    inputs' cost at today's prices × `CraftProfitPercent`.
  - Price: the region remembers a smoothed price of recent trades per item (`FDANpcRegionTradeState`). NPCs
    believe it only inside `HistoryMinPercent`..`HistoryMaxPercent` of the item's base price (`PriceHints`, else
    `DefaultBasePrice`), so dumping or a few wild trades can't make them give goods away or overpay.

Limits so NPCs can't flood or drain a market: `MaxUnitsPerOrder` and `MaxCoinsPerVisit` per NPC, `CoinReserve`,
and `NpcMarketLimits` in Project Settings for all NPCs together per region per sim day (coin committed to buy
orders, units listed and units bid per item). Cancelling an order gives its share back. The day counters and price
memory are not saved: after a restart they start fresh, which only makes NPCs more careful for a day.

Tests: `DANpcTraderTests.cpp` and `DANpcMarketEconomyTests.cpp`, filter `DA.Simulation.Trade`.

## Actors (NPC bodies)

`UDASimulationNpcProxySubsystem` (server) checks around each player every `RelevanceCheckInterval` seconds and spawns
an `ADASimulationNpc` for each living NPC whose home is within `RelevanceRadius`, up to `MaxProxies`; it removes the
body once every player is past `DespawnRadius`. The record stays the truth; the body only shows it, passes talk
requests on (`OnTalkNative`) and reports being killed.

Designer options, Project Settings > Game > DarkAge Simulation > NPC Bodies:
- `bNpcBodiesEnabled` (on): turn every body off without touching the simulation.
- `DefaultBodyLooks`: mesh + animation Blueprint + weight, for archetypes with no `Mesh` of their own (every code
  preset). Picked from the NPC's ID, so an NPC looks the same on every machine and every visit. Defaults are the
  template mannequins; point them at a character pack in `Content/ThirdParty` to dress the world.
- `GroundTraceUp` / `GroundTraceDown`: how bodies find the ground under their home point.

Per archetype, `Mesh` and `AnimClass` on the `DANpcArchetype` asset win over the defaults. A Blueprint body class
(for a nameplate widget, different capsule or effects) goes in `DefaultGame.ini` under
`[/Script/DASimulation.DASimulationNpcProxySubsystem]` as `SimulationNpcClass`; empty uses `ADASimulationNpc`.

NPCs exist only where something adds them: in `Lvl_SunderedReach` each site has a `DASettlement` actor
(placed by `scripts/editor/place_settlements.py`, population table `PEOPLE`) that founds its region once.

### Looks (who wears what)

A body's look comes from, in order: its archetype asset's `Mesh`/`AnimClass`, else the NPC looks data by faction,
trade and sex, else a default body. Looks data = `LookRules` in Project Settings (NPC Bodies) plus
`Content/DarkAge/Data/NpcLooks.json`; the most specific rule wins (faction+trade, trade, faction). A look is a body
(empty = the default body for the NPC's sex), an animation Blueprint, a weight, a sex filter and an `Outfit` list of
skeletal meshes that follow the body's animation by bone name (leader pose). In the file, `{Body}` in a path becomes
`FemaleBody` or `MaleBody`, so a pack that dresses both mannequins needs one entry. The pick uses the NPC ID, so every
machine shows the same clothes. Faction, trade and sex replicate on the body; nothing else is sent.

The file's `Body` block is the body every look without its own `Mesh` wears: mesh, idle/walk/run clips, the speeds
those clips were made at, and its placement in the capsule (`MeshHeight`, `MeshYaw`). A look with no Animation
Blueprint plays its clips straight from C++ (single-node animation, no graph): idle below `IdleSpeedThreshold`, walk,
then run above halfway between the two clip speeds, each sped up or slowed to the body's real speed (clamped to
`MinAnimPlayRate`..`MaxAnimPlayRate` on the character) and started at a random point so crowds don't move in step.
Clips are played by `UDALocomotionAnimInstance` (DAGameplay, `Animation/`): a native anim instance with no graph
that blends idles, walk and run by a smoothed speed (walk and run share one phase so the feet stay in step), cross-
fades between idles, fades starting and stopping over `AnimBlendTime`, plays one-shot actions on top, and adds a
posture (bone rotations). A look that sets `AnimClass` uses its Blueprint instead.

### Gaits (no two walk alike)

`Gaits` in NpcLooks.json: each NPC gets one by weight (its own roll, not tied to clothes), plus a pace jitter of
+-`GaitSpeedJitter`. A gait sets `SpeedScale` (real walking speed, applied on the server), `CadenceScale` (step rate),
`Posture` and optionally its own `WalkAnim`/`RunAnim`/`IdleAnims`. Clips from another skeleton play only if
`FDASmoothBodies::CanPlayOn` says so (same skeleton, or listed as a Compatible Skeleton); otherwise the body's own clips
are used. Shipped: Steady, Unhurried, Brisk, Weary, Proud, plus Relaxed, Cheerful, Watchful and Purposeful using the
MoCap Online pack (UE4 mannequin skeleton, same bone names as the CC bodies) at `/Game/MCO_Mocap_Basics`.

### Activities (work loops at the spot)

Once a body reaches its errand's spot the server sets the replicated `bAtSpot` (`IsAtErrandSpot()`), and every
machine that draws looks up an activity with `FDANpcActivities::Resolve`: entries in the `Activities` section of
NpcLooks.json for the errand and the NPC's trade win, else the errand's entries with no `Role`; several fitting entries
are split by `Weight`, picked from the NPC's ID (the same job every shift, on every machine). The activity's `Clips`
replace the idles while standing (`UDALocomotionAnimInstance::SetStandingClips`, random order, cross-faded); its `Prop`
(a static mesh) is attached to `Socket` (default `hand_r`) at `PropLocation`/`PropRotation`/`PropScale`, only while the
loop really plays. Leaving the spot or a new errand fades back to idles and hides the prop. `bPlayActivities` on the
body turns it off; `OnActivityChanged` lets a Blueprint add sounds or effects.

Shipped: labourers dig (pickaxe) or chop (hatchet) or crouch at a task; carpenters chop or hammer (mallet); smiths
strike (mallet); tanners and cooks crouch at their work (cooks hold a wooden spoon); soldiers stand guard in fighting
stances; anyone else at work stands and listens; at the market NPCs chat and listen, some holding a cup. Clips come
from Easy Building System (`/Game/EasyBuildingSystem`) and MoCap Online; props from Easy Building System's tools and
the Medieval Fantasy Kitchen Accessories pack (`/Game/Medieval_Kitchen_Accesories_01`). All three packs are
git-ignored and copied into Content per machine. The clips are on UE4-mannequin skeletons, so they play on CC bodies
only once both packs' `UE4_Mannequin_Skeleton` assets are listed as Compatible Skeletons on `SKEL_CC_Male` and
`SKEL_CC_Female`; until then the NPC stands with its idles and holds nothing. Prop offsets ship at zero and need
tuning in the editor.

### Smooth at a distance

Far-off bodies looked jerky for three reasons, all fixed: the server moved far bodies only every `FarTickInterval`
(now only with `bThrottleFarMovement`, default off); Update Rate Optimizations held skipped frames (now interpolated,
`FDASmoothBodies::ApplyMeshPerformance`); and clips switched hard as replicated speed flickered (now smoothed and
blended). Replicated movement smoothing is stretched to cover the gap between net updates
(`FDASmoothBodies::SmoothReplicatedMovement`).

The shipped file uses the ROG Modular Medieval Accessories and Robes pack at `/Game/ROG_Modular_Assets`
(git-ignored: copy it into Content on each machine): its CC bodies (they have faces) with their own idle/walk/run
clips, and the clothes fitted to them (`Characters_CC`). A catch-all rule gives everyone plain clothes; the six preset
trades and Saltgrass and Barrow soldiers get their own. If a body does not load (no pack on this machine), the NPC
gets a default body from Project Settings, unclothed. Clothing pieces that fail to load are skipped with a warning.

### Performance (Project Settings > DarkAge Simulation > NPC Bodies > Performance)

| Option | Default | What it does |
|--------|---------|--------------|
| `bUpdateRateOptimizations` | on | Distant bodies animate at a lower rate (URO). |
| `bOnlyAnimateWhenSeen` | on | No bone updates for bodies no camera sees. |
| `BodyDrawDistance` / `OutfitDrawDistance` | 6000 / 0 (= body) | Not drawn beyond this. |
| `MinLOD` | 0 | Never finer than this detail level; 1-2 cuts triangles. |
| `bBodiesCastShadows` / `bOutfitsCastShadows` | on / on | Shadow passes per piece. |
| `bClothSimulation` | off | Cloth physics on cloaks and robes. |
| `bFixedBounds` | on | No per-frame bounds work. |
| `FarDistance` / `FarTickInterval` | 2500 / 0.4 s | Bodies with no player this close check errands less often. |
| `bThrottleFarMovement` | off | Also move far bodies less often on the server (cheaper, but steppy). |
| `NetUpdateFrequency` / `NetCullDistance` | 10 / 7000 | Network sends per second, and how far away players still get the body. |

Clothes follow the body's pose and bounds (leader pose, `bUseBoundsFromLeaderPoseComponent`), so they add draw calls
but no animation work. No material instances are created, so every body shares the pack's materials. How many bodies
exist at once is still `MaxProxies` and `RelevanceRadius` on the proxy subsystem.

### Errands (bodies walking)

Each body (server) reads its record every `ErrandCheckInterval` and walks where the simulation says the NPC is:

| Record | Errand | Where |
|---|---|---|
| `Resting` | Home | its home point |
| `Working` | Work | its own fixed spot in the settlement's work area |
| any, while a bell calls | Gather | a ring around the bell, facing it (see below) |
| `Idle`, just traded | Market | a spot in the market square, for `MarketVisitSeconds` |
| `Idle`, routine at a meal at home | Home | its home point |
| `Idle`, routine at the tavern, prayer or a town event | Tavern, Pray, Festival | a spot there, facing the middle |
| `Idle` | Wander | random points around the settlement, pausing `WanderPauseMin`-`WanderPauseMax` at each |

A market visit is noticed when the record's `NextTradeSimTime` moves on, so it needs `bNpcTradingEnabled`.
Bodies use a plain `AAIController`: through the nav mesh when `bUseNavMesh` and one exists, else straight over the
ground. A stalled walk is retried `MaxMoveRetries` times, then the body waits there. The errand replicates and fires
`OnErrandChanged` on every machine, for work loops and props in a Blueprint body. The body never changes the record.

`UDASimulationNpcProxySubsystem::CallGathering(Region, FDANpcGathering)` calls a region's bodies together for a while:
where, how close, until when, what share of them, and whether people at work or resting at home come too
(`FDANpcBodyErrands::AnswerCall`). `ADATownBell` in `DALivelihoods` uses it; see `16-Starting-Town.md`.

Places come from the region's `DASettlement` (Settlement > Places: `WorkArea`, `MarketArea`, `TavernArea`, `PrayerArea`, `FestivalArea` as draggable diamonds, radii, `WanderRadiusFraction`). A region with no settlement does everything within `HomelessWanderRadius` of home.
Per-body tuning (walk speed, pauses) is on the body class defaults; make a Blueprint child to change it.

### Glancing and greeting (client look, server greeting)

`UDANpcAttentionComponent` sits on every `ADASimulationNpc`.

**Glance (client side, nothing sent).** A few times a second each body looks at the players its machine knows of
(`FDANpcGlance`): the nearest one within `NoticeRange` and `NoticeHalfAngle` catches its eye for 1.5 to 3.5 s, then it
looks away and rests 3 to 8 s. Someone walking off, behind it, or out of reach of head plus eyes ends the glance early.
Bodies far from the local player check once a second. C++ animated bodies (`UDALocomotionAnimInstance`) turn the neck,
head and eye bones themselves: eased, capped in speed, smaller head turns while walking, eyes taking what the head can't
reach (`FDALookAtMath`). The bone list (`Look > HeadBones`, `EyeBones`) names mannequin, Character Creator and MetaHuman
bones; missing ones are skipped and the shares rescaled. A body nobody looks at costs nothing in the animation. An
Animation Blueprint body reads `GetLookTarget` and `GetLookAngles` for a Look At node.

**Greeting (chosen on the server).** Once a second (`CheckInterval`) a body looks for a player within `GreetRadius` in
front of it that it can see, not greeted (or skipped) in the last `PerPlayerCooldownSeconds`, and greets them
`GreetChance` of the time, at most every `NpcCooldownSeconds`. `FDANpcGreetingRules` picks the kind from the record:

1. Hostile to someone it believes hurt it or its family (fearful instead if its Safety is low).
2. Fearful of a Notorious or worse player, wary of a Wanted one or one it has heard bad things about (infamy tier from
   `UDAInfamySubsystem`; opinion from its memories, rumours included, weighted by confidence and salience, more for
   deeds done to itself or kin).
3. Grieving if a relative died in the last `GriefSimHours`.
4. Grateful to someone who helped it or its family; then hungry, tired (or resting), warm to someone it likes.
5. Otherwise a nod or a plain hello.

The server sends one unreliable multicast: the kind (one byte), a line number (one byte) and the player. Clients look the
words up (`DANpcGreetingLines.cpp`, localizable), show them under the NPC's nameplate for `BarkSeconds` (DarkAge UI >
Nameplates > `bShowNpcGreetings`), hold the greeted player's gaze for `GreetLookSeconds`, play the gesture clip for that
kind if `Greetings > Gestures` has one that fits the skeleton, and fire `OnGreeted` (bind it in a Blueprint body for
sounds or custom gestures). Nothing a client sends feeds the choice.

Tuning: Project Settings > Game > DarkAge Simulation > NPC Bodies > Glance and Greetings.

### Names and talking (client, DAUI)

`UDAUINameplates` floats each nearby body's replicated title over its head, nearest first, faded by distance and
hidden behind walls. Project Settings > Game > DarkAge UI > Nameplates: on/off, range, fade, max count, height, font
size, line of sight. Pressing E on a body sends the talk request; the server's `FDADialogueResult` opens
`UDAUIDialogueWindow` (offered work, turn-ins, hire quotes). It closes on Farewell, Escape, the NPC dying or leaving, or
the player walking past `TalkWalkAwayDistance` (DarkAge UI > Talking).

## Content setup

1. Make item and recipe assets as in [Items and Inventory](06-Items-and-Inventory.md).
2. Make NPC archetypes as data assets of class `DANpcArchetype` under `Content/DarkAge/NPCs/Archetypes/`.
   The asset name is the archetype ID (for example `Npc_Baker`). Don't rename shipped archetypes.
3. Fill in needs, consumables (item + need + restore amount) and work recipes.
4. In a server or standalone session, use the console:
   - `DA.Sim.AddNpc Npc_Baker 5` adds five bakers.
   - `DA.Sim.Dump` logs every NPC's needs, action and inventory.
   - `DA.Sim.Kill 3` kills NPC 3 for good. `DA.Sim.Kill 3 42` records player 42 as the killer.
   - `DA.Sim.Memories 3` logs what NPC 3 remembers.
   - `DA.Sim.Beliefs Region_Heartland 42` logs what that region believes about player 42.
   - `DA.Sim.Gossip` runs a gossip tick now.
   These are cheat commands and are compiled out of shipping builds.

## Tests

`Source/DASimulation/Private/Tests/DANpcSimulationTests.cpp` and `DANpcSocialTests.cpp`, under `DA.Simulation`,
with the shared fixture in `DANpcSimTestData.h`. They need no world: items, recipes and archetypes are transient
objects.

| Test | Checks |
|------|--------|
| `Clock.FourToOneRatio` | 4:1 default, 15 real s = one 60 s step, partial frames add up, six real hours = one sim day, bad input ignored. |
| `Clock.CapsStepsAfterHitch` | Step cap, dropped time counted, next frame normal. |
| `Needs.DecayAtArchetypeRates` | Per-hour decay from the archetype, clamping at 0. |
| `Needs.EatsSharedItemsFromInventory` | Eats only when below threshold and only what it holds; inventory goes down. |
| `Needs.RestsAtHomeUntilRecovered` | Rests when tired and stops at `RestUntil`. |
| `Work.CraftsFromSharedRecipes` | Uses the shared recipe, `CraftSeconds × ratio` duration, inputs taken at the end, same result as a player craft. |
| `Routine.*` | Grid follows sunrise and sunset, festival beats work beats sleep, presets and overrides, overrides save, a five-day life with one sleep a night. |
| `WorldYear.RoutinesFeedTheWorldForAYear` | The one-year world test with routines on. |
| `Work.CraftRechecksInputsAtTheEnd` | Inputs removed mid-craft: craft fails, inventory untouched. |
| `Death.DeadNpcsNeverAct` | No decay, eating, work, events, spawning or inventory access after death; second kill refused; IDs not reused. |
| `Death.StarvationIsPermanent` | Starves after the allowance and stays dead when conditions improve. |
| `Determinism.SameInputsSameWorld` | Two runs of 20 NPCs over 3000 steps give identical records and events. |
| `Spawn.ArchetypeSetsTheStart` | Unknown archetype refused; slots, starting items and home copied; spawn family links made both ways; links to unknown NPCs dropped. |
| `Memory.FadesOverSimTime` | Half-life fading, rumours faster, forgetting below the threshold, half-life 0 never fades. |
| `Memory.EvictsLeastSalientWhenFull` | Never over capacity, weaker memories ignored when full, least salient then oldest evicted, capacity lowered later. |
| `Memory.SameStoryMergesNotDuplicates` | One memory per fact; first-hand beats rumour; corroboration only from a new, closer teller; loops don't inflate; rumour confidence capped; first-hand views combine. |
| `Memory.WitnessesRememberIncidents` | Witnesses in range and region only, nearest first up to the cap; the target remembers as involved; the dead see nothing. |
| `Family.LinksAreTwoWay` | Parent, child, spouse and sibling links both ways; refusals (third parent, loops, marrying family, second living spouse); relatives list. |
| `Family.LinksSurviveDeath` | Links kept after death; relatives remember the death without the killer; a witness knows the killer; a dead relative learns nothing; remarriage; the dead record never changes. |
| `Rumour.FidelityDropsEachHop` | Each hop: confidence ×0.8, salience ×0.85, growing time doubt, bounded drift; lost details stay lost; same seed same copy; distortion escalates but keeps the culprit. |
| `Rumour.SpreadsWithinRegionLosingDetail` | A story reaches several NPCs in its region and none outside, second- and third-hand, never certain. |
| `Rumour.DeadNpcsDoNotSpread` | The only witness dies before telling: nobody ever hears it, while the living keep talking. |
| `Rumour.BudgetIsBounded` | Conversations capped per tick; speakers take turns so everyone gets a turn. |
| `Rumour.RetellWaitsForCooldown` | A story is retold once, then not again until the cooldown ends. |
| `Rumour.SameSeedSameRumours` | Two runs with one seed give identical memories; another seed differs. |
| `Rumour.RegionBeliefsAboutAPlayer` | Region query: believers grow as word spreads, confidence filter, other region and innocent player see nothing. |
| `NpcBody.Glance.*` | Nearest in range and in view, notice cone, walking reach, glance length then cooldown, letting go when someone walks off or behind, a greeting holding the gaze, deterministic rolls. |
| `NpcBody.Greeting.*` | Opinion from memories (kin and self weighting, confidence floor, lost culprit), grief window, the priority order with infamy tiers, lines and seeds, cooldowns. `Greeting.Text` checks every line has words. |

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
   Save the social system's `NextFactId` and gossip state too.
2. **Report incidents from gameplay.** Call `ReportIncident` from server combat, theft and trade code, with the
   player's persistent ID, and `KillNpcBy` when a player kills an NPC.
3. **Infamy and bounties.** Read `GetBeliefsAbout` per region to set a player's infamy there.
4. **Families, part two.** Pairing NPCs, births that create new records linked with `LinkParentChild`,
   inheritance of a dead NPC's inventory, ageing (`EDANpcDeathCause::OldAge`).
5. **Rumour across regions.** Travellers and market towns carrying stories between regions.
6. **Markets, part two.** NPCs trade for their needs now (see Market trading). Next: travelling traders between
   regions, and NPCs choosing work by what sells.
7. **Item fragments for consumables.** Move "what this item restores" from the archetype onto the item
   definition once the equipment work in `DAGameplay` settles, so players and NPCs eat by the same data.
8. **Proxy actors** near players, as described above.
9. **Scale.** Profile at a few thousand NPCs; if a step gets expensive, spread NPCs across steps (each NPC
   steps every Nth tick with N × the time) while staying deterministic.


## One-year world test

`DALivelihoods/Private/Tests/DAWorldYearHarness.*` and `DAWorldYearTests.cpp` (`Automation RunTests DA.Simulation.WorldYear`).
The harness reads `Data/World/sundered_reach_sites.json`, founds every site with the `PEOPLE` table of
`Scripts/editor/place_settlements.py` (mirrored in `DAWorldYear::GetFoundingRoles`; keep the two in step), and steps one
calendar year (96 days) on 5-minute steps: NPC simulation, farms every half hour, and hourly NPC market visits with the
shipped caps. Each season it reports alive, dead, starving (Hunger at zero for 48 sim hours), meals per NPC per day,
food farmed, farm jobs, tools and weapons made, food, grain and tools held, and units traded.

- **Hard failures:** coin conservation (purses, escrow, claims, fees and tax) and item conservation (items change only by
  crafting, eating and farming), every sim day; determinism; 5-minute steps telling the same story as 1-minute steps.
- **Report-only (warnings):** no settlement dies out, at least 90% of founders alive, at most 10% starving, at least one
  meal per NPC per day, tools still made, grain still stored. `FSurvivalRules::bReportOnly` turns them into failures.
- **Scenarios:** `FoundedWorldSurvivesAYear` is the placed map. `FarmedWorldSurvivesAYear` adds farmers, two village
  fields per resident and a hen run per two homes, to ask whether the farm tuning can carry a village.

Findings on master (Dec 20 2026, confirmed by a local UE 5.9 run):
1. The placed map has no farms or farmers, and NPCs cannot gather, so all 323 NPCs are at zero food by day 4.5 for the
   rest of the year. Nobody dies only because `StarvationDeathSimHours` is 0. Smiths stop making tools after spring.
2. Farmers and labourers spend 7 to 18 in two-hour shift blocks (`bWorksShifts`), and the farm step only gives jobs to
   idle NPCs, so field work happens only in the evening. With shifts off for those roles, farm jobs went up five times.
3. Farm food stays in the packs of whoever grew it. Preset archetypes buy only meat (`bTradeForNeeds` off), so other
   NPCs starve next to about 9,900 stored food units in winter. Grain is never stored into winter.

Food economy, first fixes (branch `fix/npc-food-economy`):
- `FDANpcTrader::BuildNeedGoods` buys the first food on the archetype's list that someone is selling in the region, not
  always the first on the list (roast meat, which no NPC makes without a player's meat).
- Preset archetypes trade for their needs (`bTradeForNeeds`), and farmers and labourers no longer work shift blocks,
  so they are free for farm jobs all day.
- Farm scenario, before → after (meals per NPC per day by season): 0.83, 0.52, 0.42, 0.11 → 1.50, 1.05, 0.82, 0.31.
  Units traded in spring 69 → 3,291. Still failing: by winter 366 of 389 starve beside 5,663 stored food units and trade
  stops. Soldiers, smiths and carpenters earn nothing from other NPCs, so their coin runs out buying food (a soldier
  had 39 coins left by day 15). Open design question: wages, or neighbours sharing food without coin.
- The placed map still has no farms or farmers, so `FoundedWorldSurvivesAYear` is unchanged.

Food sharing and settlement farms (same branch, Dec 22):
- `FDANpcSharing::ShareFood` (setting `bNpcFoodSharing`, on): once per server frame, a hungry NPC holding no food takes
  one unit from a neighbour in its home region who holds more than its own `FoodStockSimHours` stock. No coin moves.
- `ADASettlement` plans its own farm at begin play (`bPlanFarm`, `FieldsPerResident` 2, `HomesPerHenRun` 2) through
  `FDASettlementPlanner::PlanFarm`: village fields keyed `<Region>_FieldNN` and hen runs keyed `<Region>_HenRunNN` at
  homes, registered with `UDAFarmSubsystem` (a save keeps each site's state). `place_settlements.py` founds farmers
  (1 to 3 by size). Re-run the script in the editor so placed settlements get the new roles.
- Placed world now (meals per NPC per day by season): 1.53, 1.23, 1.16, 0.24; starving 62, 166, 104 and 389 of 389.
  Winter still fails: only turnips grow, every unit grown is eaten the same season (food held at autumn's end: 160),
  and hen runs die out in spring because no spare grain is left to feed them (705 hens). Next: tune farm output so
  autumn leaves a store (yields, winter crops, bread from stored grain), then turn the survival checks into failures.

Winter tuning (same branch, Dec 22). The year now passes and the survival checks fail the test again:
- Crop yields x4 (wheat 32, turnips 24, cabbages 20 per field) and cabbages sown in autumn and hardy through winter.
  At x3 most villages ran out in late winter; at x3.5, 169 of 389 were starving at year's end.
- Food listings are capped: an NPC keeps at most `MaxFoodListed` (presets 3) of each food on the market and keeps the
  rest in its pack for its neighbours. Without it the harvest sat unsold in escrow (9,800 units in midwinter), priced
  above what anyone with coin left would pay.
- NPCs buy the cheapest meal on offer (best ask per hunger restored), and `PriceHints` price farm food for everyone
  (grain and turnips 1, cabbages and milk 2, bread 3). Farmers no longer list their harvest through fixed goods.
- Placed world now: starving 0 at every season's end, 2.8 to 3.1 meals per NPC per day, 16,924 food units left at
  year's end. Hens still die in numbers in spring (568), which the checks don't cover yet. "Smiths make tools" stays a
  warning: ore comes only from players.
- Hens in spring (unbuilt, numbers still to come from the year test): hens find half their feed outside winter
  (`FDAAnimalSpec::ForageShare`), `PlanFarm` starts each run with a full trough, and a field worker tops up a neighbour's
  household trough below 35% from food beyond `FDAFarmRules::NeighbourFeedKeepsFood` (6 units; negative turns it off).
  First run (Dec 22): spring to autumn passed, but 14 of 208 runs stood empty at winter's end. Likely cause, from a
  rough model outside the engine: the two holds (7 runs each, 3 field workers for 13 people) run out of grain, turnips
  and cabbages in winter, when full pens of 8 ate only from the trough. So hens now find 35% of their feed in winter too
  (`WinterForageShare`), and from autumn households slaughter down to `FDAFarmRules::WinterFlockShare` of a pen's
  capacity (0.65, so 5 of 8 hens; 1 turns it off) and stop breeding there until spring. Not yet confirmed by the year
  test, whose failure line now names the settlements with empty runs.
  The year test fails if the flock drops under 90% of its founding size or over 5% of the hen runs stand empty at any
  season's end.

Ore, timber and tools without players (Dec 24, branch `feature/npc-ore-and-timber`). Hens first: the year test in a
stand-in build of current master keeps every hen run alive all year (2,660 hens founded, 1,900 at year's end, no run
empty), so PRs 115 and 144 fixed that. Smiths, though, made 56 tools in spring and none after, because ore and logs came
only from players. Now:
- Settlements with five or more labourers and farmers get village workings from `FDASettlementPlanner::PlanWorkings`
  (`ADASettlement::bPlanWorkings`): an iron seam (`Working_IronSeam`, 4 ore every 4 sim days) if they found a smith and a
  woodlot (`Working_Woodlot`, 2 logs every 4 sim days) if they found a carpenter. They are farm plots whose
  `FDACropSpec::bWorkedYearRound` lets them be opened in any season, with no tending, full yield and no rot. Holds and
  hamlets get none: with the seam taking two of a hold's four field hands, its soldiers starved in winter.
- Nothing at a working is a fixed rate (`FDAWorkingSpec`, all smooth and tunable). A load is `BaseYield` (seam 5,
  woodlot 3) times four factors: the worker's skill (`Skill_Mining` / `Skill_Woodcutting`, 0..100, 0.6x for a novice to
  1.4x for a master, steep early and flat late), their tool's condition (0.6x near breaking), their vigour from Hunger and
  Rest (0.55x when starving or exhausted) and the site's richness (0.35x worked out). Each load teaches skill (less near
  100 and when tired), wears the tool (slower in skilled hands, faster in tired ones; at 0 it is used up,
  `EDAFarmEventType::ToolWorn`) and takes richness out of the site, which comes back about 2% a day. How fast a working
  comes ready follows the season (frozen ground slows the seam; felling goes best in winter) and the region's weather
  (rain, snow, wind and lightning, eased in, down to half pace in a storm; only regions that already have weather).
  Skills start at a seeded 5 to 30 per NPC and, with tool condition, are saved in the farm section (version 2; version 1
  saves still load). Labourers start with a pickaxe and an axe, buy a new one from the smith (fixed goods, up to 1
  each), sell ore and logs at what the smith and carpenter pay (price hints 6 and 4), and stop digging while they carry
  an unsold load. Labourers have 20 slots for it.
- `UDANpcArchetype::StopWorkAtHeld` (smith 3, carpenter 4): a recipe is skipped while the NPC holds that many of each of
  its outputs unsold. Without it the smith spent its whole purse on ore for pickaxes nobody bought, coin piled up with the
  labourers, trade stopped by winter and 16 hen runs of poor households emptied.
- Year test (stand-in build): tools made 292 / 183 / 46 / 27 by season, ore dug 735 to 951 a season, hens and starving
  the same as master (12 starving at year's end on both). "Smiths make tools" and "ore is dug" are now failures, not
  warnings. Players remain the main supply: one iron vein gives a player 5 to 10 ore.
