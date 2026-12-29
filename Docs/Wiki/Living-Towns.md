# Living Towns

Living Towns makes DarkAge settlements rise and fall with the people and resources they really have. Once a world day, at noon, the server counts every town from the live NPC, field and pen records (never estimates), keeps running averages and judges each town's mood. A town is founded once and, if everyone in it dies, stays empty. A thriving town with builders stakes out and raises new houses on clear ground; a shrinking one boards up its own houses from the edge in, and those fall to ruin. Houses placed in the level are map art and never change.

Code: `Source/DALivelihoods/{Public,Private}/Towns/`, on top of the `DABuilding` structure record. This is built in stages; this page covers what is on master.

## How it plays

1. **Each settlement registers as a town.** At begin play every `ADASettlement` registers its region, faction and land survey with the town ledger, then founds its people if the region has never been settled.
2. **The noon count.** Once per world day at 12:00 on the world clock (the same clock NPC shifts and the sun follow), every town is counted: people by trade, idle hands, starving, days of food in packs, coin, building goods, fields, animals and deaths since the last count.
3. **Averages and mood.** The count feeds 7-day running averages, and the averages decide the mood: Thriving, Steady, Strained, Failing or Empty. One bad day does not turn a town over.
4. **Founded once.** A town whose people all die is remembered as founded and stays empty through restarts. It is not a respawner.
5. **Visible growth.** After each count, a town may stake out a house plot, raise a house over four world days with a full crew, reoccupy an empty house, or board one up. Boarded-up houses fall to ruin after 20 world days (5 real days at 4:1). At most one building is started, reoccupied or boarded up per town per day, so change can be watched.
6. **Admins can look.** `da towns` lists every town as it is now; `da town <region>` shows one in full, with averages, land and its own buildings.

## Rules and numbers

### The count (`FDATownRules`)

All defaults from [`DATownTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownTypes.h) and `DATownTypes.cpp`. Tuned under Project Settings > Game > DarkAge Towns.

| Setting | Default | Meaning |
|---|---|---|
| `AverageDays` | 7 | Days the averages look back over |
| `CountHour` | 12.0 | World-clock hour of the daily count (midday finds people at work) |
| `StarvingAfterSimHours` | 24 | Counts as starving once Hunger has sat at zero this long |
| `MaterialItems` | `Item_Log`, `Item_Plank`, `Item_Stone`, `Item_IronOre`, `Item_IronIngot`, `Item_Salt` | Goods counted as building materials |
| `ThrivingFoodDays` | 12 | Thriving needs at least this many days of food in hand... |
| `ThrivingMaxStarvingShare` | 0.02 | ...and no more than this share starving |
| `StrainedFoodDays` | 3 | Strained below this many days of food... |
| `StrainedStarvingShare` | 0.1 | ...or above this share starving... |
| `StrainedKilledShare` | 0.01 | ...or above this share killed per day |
| `FailingStarvingShare` | 0.4 | Failing above this share starving... |
| `FailingKilledShare` | 0.05 | ...or above this share killed per day |

### Mood (`FDATownLedger::Judge`)

Checked in this order against the averages (and today's head count for Empty):

| Mood | When |
|---|---|
| Empty | Nobody lives there today |
| Failing | Average starving share over 40%, or killed share over 5% a day |
| Strained | Under 3 days of food, or over 10% starving, or over 1% killed a day |
| Thriving | 12 days of food or more and at most 2% starving |
| Steady | Anything else |

### What a resident counts as (`FDATownCensusTaker`)

| Figure | How it is counted |
|---|---|
| People, people by role | Living NPCs whose `HomeRegion` is the town; role from the preset archetype ID (None for custom archetypes) |
| Starving | Hunger at 0 and `StarvingSeconds` at least `StarvingAfterSimHours` |
| Idle | Action is Idle at the moment of the count **and** no farm job in the last 24 sim hours |
| Food held | Sum over each resident's menu of count x hunger restored (on the 0..1 need scale) |
| Food per day | Sum over residents of Hunger `DecayPerSimHour` x 24 (1.0 per preset NPC) |
| Food days | Food held / food per day |
| Coin | Sum of residents' purses |
| Materials | Units of each `MaterialItems` entry in residents' packs |
| Fields, fields sown | Farm plots with that region; sown = not Fallow |
| Animals | Animals in pens with that region |
| Deaths, killed | Records of the town that died since the last count (looking back at most 1.5 sim days); killed = cause `Killed` |

**Not counted:** food and goods listed on the market, and crops standing in the field.

### Averages (`FDATownLedger::ApplyCount`)

Each count blends today's figures into the averages with weight 1 / min(days counted, `AverageDays`):

```
average += (today - average) x weight
```

So the first days are a plain average of what there is, and after 7 days each new day moves the average by a seventh (an exponential moving average, not a strict 7-day window). A day missed because the server was down is not made up. Averaged figures: people, food days, starving share, idle share, and killed share (killed / (people + deaths since the last count), so a massacre reads as a share and never more than everyone).

### Growth (`FDATownPlotRules`)

Defaults from [`DATownPlots.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownPlots.h) and [`DATownSettings.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownSettings.h):

| Setting | Default | Meaning |
|---|---|---|
| `ThrivingExtra` | 0.5 | A thriving town builds 50% more than its people strictly need |
| `SpareBuildings` | 1 | Buildings kept beyond the need before boarding up starts |
| `BuilderRoles` | Carpenter, Labourer | Trades that put up buildings |
| `BuildersPerSite` | 3 | Builders one site keeps busy; a town with at least one builder can run one site |
| `BuildDays` | 4.0 | World days a full crew takes from first post to finished roof |
| `PlotSpacing` | 1700 cm | Distance between neighbouring plots |
| `PlotHalfExtent` | (550, 500) cm | Half depth and half width of a plot |
| `OpenMiddle` | 1500 cm | Open ground kept around the heart of the town |
| `RoadHalfWidth` | 300 cm | Half the width kept clear along a road, to the plot's corner |
| `RuinAfterDays` | 20 | World days a boarded-up building stands before it falls in |
| `MaxPlotSlope` | 140 cm | Most the ground may rise or fall across a plot (on `UDATownSettings`) |

Buildings a town needs (`FDATownPlotPlanner::CountNeeded`):

```
needed = ceil(average people x (founding buildings / founding people) x (1 + extra))
```

`founding buildings` is the settlement's `FoundingBuildings`, or one per founder when that is 0. It is 0 for an empty or unfounded town.

| Threshold | Value |
|---|---|
| Build up to | `needed` with extra = `ThrivingExtra` if Thriving, else 0 |
| Keep up to | `needed` with extra = `ThrivingExtra`, plus `SpareBuildings` if anyone lives there |

Between these two a town leaves things alone, so moving in and out of Thriving does not board up what it just built.

Crews: sites at once = max(1, builders / `BuildersPerSite`) when the town has at least one builder, else 0. Progress per day on each site = min(1, builders / `BuildersPerSite`) / `BuildDays`, so a full crew finishes in 4 world days and one builder alone takes 12. A Failing or Empty town builds nothing.

### Daily plan (`FDATownPlotPlanner::PlanDay`)

Plots are listed from the town's heart outwards. Each day, at most one plot per step:

1. **Too many** (standing + sites above keep-up-to): unstake the furthest staked plot; else abandon the furthest half-built site; else board up the furthest standing house. One per day.
2. **Too few** (standing + sites below build-up-to, and the town can build): reoccupy the nearest derelict house (a finished one at once; an unfinished one only if a crew is free); else, if a crew is free, stake out the nearest free plot; else clear the nearest ruin. One per day.
3. **Work:** each staked or building plot, nearest first, gets one crew's day of progress while crews last. Progress of 0.999 or more counts as finished.
4. **Decay:** a derelict plot that has stood `RuinAfterDays` collapses to a ruin.

| Plot stage (`EDATownPlotStage`) | Meaning |
|---|---|
| Free | Bare ground |
| Staked | Marked out with stakes |
| Building | Going up |
| Standing | Finished and lived in |
| Derelict | Boarded up, or left half built |
| Ruined | Fallen in |

Steps (`EDATownPlotStep`): Stake, Build, Unstake, Abandon, Reoccupy, Collapse, Clear. Protected plots (placed houses, and free ground that cannot be built on) are never touched.

No materials are used yet: towns have no store of wood and stone, so building is paced by people and days alone.

## How it works

### Pieces

| Piece | File | What it does |
|---|---|---|
| `FDATownLand` | [`DATownTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownTypes.h) | What the ground around gives; set on each `ADASettlement` |
| `FDATownResident`, `FDATownCensus` | same | One count of one town |
| `FDATownAverages`, `FDATownState` | same | Averages and the lasting record |
| `EDATownMood` | same | Thriving, Steady, Strained, Failing, Empty |
| `FDATownLedger` | [`DATownLedger.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownLedger.h) | Pure rules: register, found, count day, apply a count, judge, restore |
| `FDATownCensusTaker` | [`DATownCensusTaker.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownCensusTaker.h) | Counts all towns in one pass over the live NPC, field and pen records; reads only |
| `UDATownSubsystem` | [`DATownSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownSubsystem.h) | Server only; checks the clock, runs the daily count, saves `DATowns`, fires `OnTownsCounted` |
| `UDATownSettings` | [`DATownSettings.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownSettings.h) | Project Settings > Game > DarkAge Towns |
| `FDATownPlotPlanner`, `FDATownPlotRules`, `FDATownPlotSite`, `FDATownPlotView`, `FDATownPlotAction` | [`DATownPlots.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownPlots.h) | Pure growth rules: where plots are and what each day does |
| `UDATownGrowthSubsystem` | [`DATownGrowthSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownGrowthSubsystem.h) | Turns each day's plan into structure requests |
| `UDAStructureSubsystem` | `DABuilding` | Keeps, saves and shows the buildings (see [Building](Building)) |

**The ledger never creates or moves anything.** Every figure is counted from real records.

### The daily count

```mermaid
flowchart TD
    A[Timer every CheckRealSeconds, 15 s] --> B[Count day from world clock at CountHour]
    B -->|first look, same day, or day below 0| X[wait]
    B -->|new day| C[CountNow: FDATownCensusTaker::CountAll]
    C --> D[ApplyCount for every registered town]
    D --> E[Judge mood]
    E --> F[Log: people, towns, empty]
    F --> G[OnTownsCounted]
    G --> H[UDATownGrowthSubsystem::HandleTownsCounted]
```

`UDATownSubsystem::CheckClock` computes the count day as `floor((calendar seconds - CountHour x 3600) / 86400)`, where calendar seconds = `WorldTimeRules.ToCalendarSeconds(sim seconds) + world clock offset`. That is the same calendar NPC schedules follow, so midday here is midday for them, including after `da time` or `da skip`. The first look only records the day: a server started after today's count hour waits for tomorrow's. `ApplyCount` refuses only a repeat of the same day, not an earlier one, so a world clock set back does not stop the counts.

A town with people that was never marked founded (for example a world saved before the ledger existed) is marked founded at its first count, with founding people = people + deaths since the last count. When a founded town's count finds nobody, `EmptySinceDay` is set.

### Founded once

`ADASettlement::SeedIfEmpty` used to refill any region with no living NPC, so a town that died came back at the next restart. Now it founds a region only if the ledger does not know it as founded and no record, living or dead, calls it home (a world saved before the ledger still remembers its towns by their graves). `UDATownSubsystem::MarkFounded(Region, People)` resets the town's record to a fresh founded state, keeping the last count day and time so the day is not counted twice and old deaths are not counted against the new town.

- `bRefillEmptyTowns` (Project Settings > DarkAge Towns, default off) restores the old refill behaviour for test worlds.
- `da refound <region>` settles one emptied town again (development builds only). It is refused while anyone lives there.

### Land survey

`FDATownLand` on each settlement:

| Field | Meaning |
|---|---|
| `bSurveyed` | False until the survey is copied in ("nobody has looked", not "barren") |
| `Fertility` | How well crops do, 0..1 (default 0.5) |
| `FieldRoom` | Most 30 m field strips the dry, gentle ground within walking distance has room for |
| `Woodland`, `Stone`, `Ore`, `Salt` | Shares of the ground around, 0..1 |
| `WaterDistanceMetres` | Metres to open water; negative = none near |
| `RoadLinks` | Roads that end here |

`scripts/editor/survey_land.py` reads the terrain heightmap and the site plan and writes `Data/World/sundered_reach_land.json`. Everything is read from the shape of the ground, because the map has no forest, rock or ore data yet: fields and woods within 200 m of the site (`REACH`, the farm `WorkRadius`), stone, ore and salt within 600 m (`QUARRY_REACH`), water within 800 m (`WATER_REACH`). Named salt pans, ore hills and quarries come from `Data/World/sundered_reach_resources.json` when it exists (salt then comes from named deposits only). `place_settlements.py` copies the survey onto the settlement actors, because packaged builds do not ship `Data/World`, so that script must be re-run in the editor before `da town` shows any land.

The survey on master covers 75 sites. Of those, 42 have no ore ground in reach, 6 have some salt, and 36 have no open water in reach.

The ledger stores land but no rule reads it yet: which upgrade suits which town is planned as a separate function.

### Where towns build

`UDATownGrowthSubsystem::RunDays(Settlement, Town, Days)` works through one or more days for one town:

1. `FDATownPlotPlanner::PlanSites` lays out a loose grid around the settlement out to its `Radius`, keeping `OpenMiddle` clear, sorted nearest first. Each plot's key is `<Region>_Plot<east><north>` in grid steps (for example `Region_town_01_Plot-2+1`), so new settings never swap plots. Positions are jittered by a CRC of the key (never enough for two plots to touch), each plot faces the heart of the town (with up to 10 degrees of jitter), and plots across a road's line out of town are marked `bOnRoad`.
2. Roads come from `Data/World/sundered_reach_sites.json` (`roads` entries, `from` and `to` site IDs), taken as straight lines. Packaged builds do not have that file, so they see no roads.
3. `KeepFieldsClear` registers the market square and every farm field of the town as keep-clear areas with the structure record (fields as 300 x 300 cm).
4. The placed houses count first, as protected Standing plots (`GetFoundingBuildings`: `FoundingBuildings` or one per founder).
5. For each planned site, an existing structure (looked up by key) gives its stage, progress, protection and days in stage. The nearest site with no structure is tested with `FindBuildingGround`: not on a road, footprint clear of other structures and keep-clear areas, line traces down to the static ground at the middle and four corners (the lowest solid hit is the ground; anything above it is a roof or a branch), a rise or fall no greater than `MaxPlotSlope`, and nothing solid in a box the size of the plot and 4 m high set at the highest corner. The house is placed at that highest corner, so its floor is never under the grass. Only the first buildable free site of the day is offered; the rest are treated as protected for that day.
6. `PlanDay` decides; the subsystem carries the steps out with `UDAStructureSubsystem`: `RequestStructure` (purpose "Home", owner kind Town, owner key the region, seeded by the plot key) for Stake, `SetProgress` for Build, `ClearStructure` for Unstake and Clear, `SetState` Derelict for Abandon, Standing or Building for Reoccupy, Ruined for Collapse.

`HandleTownsCounted` runs one day for every settlement in the world after each count. The growth subsystem remembers nothing itself: every plot is looked up by key in the structure record, which saves it. It also gives the structure record the simulation's world clock, so a boarded-up house keeps its age through a restart.

If only part of a town is loaded (as in the editor away from the player), houses not loaded yet cannot be seen by the ground check. A dedicated server loads the whole map.

## Server authority and replication

- `UDATownSubsystem` and `UDATownGrowthSubsystem` are never created on a client (`NM_Client`), and nothing is reachable from an RPC.
- The census only reads NPC and farm records.
- Buildings are replicated by the `DABuilding` structure record (a small struct per structure, drawn the same on server and clients). See [Building](Building).
- `da towns` and `da town` only read. `da refound` and `da growtown` are Developer role and development builds only.

## Data assets, settings and content

### Project Settings > Game > DarkAge Towns (`UDATownSettings`)

| Category | Setting | Default | Meaning |
|---|---|---|---|
| Towns | `bTownLedgerEnabled` | true | Off = no daily count; towns still remember being founded |
| Towns | `bRefillEmptyTowns` | false | Re-found emptied towns at startup (test worlds) |
| Towns | `CheckRealSeconds` | 15 | Real seconds between looks at the world clock; the count is once per world day |
| Towns | `Rules` | see above | `FDATownRules` |
| Growth | `bTownsBuild` | true | Towns raise, board up and lose their own buildings after each count |
| Growth | `PlotRules` | see above | `FDATownPlotRules` |
| Growth | `MaxPlotSlope` | 140 cm | Keep it under the house's footing depth (DarkAge Building) |

### On each `ADASettlement`

| Setting | Meaning |
|---|---|
| `Region`, `FactionId` | The town's identity in the ledger |
| `Radius` | How far plots are planned |
| `FoundingBuildings` | Houses already standing in the level (0 = one per founder). Never boarded up or lost |
| `Land` | The survey (`FDATownLand`) |
| `MarketArea`, `MarketAreaRadius` | Kept clear of building |

### Files

| File | Used by |
|---|---|
| `Data/World/sundered_reach_land.json` | `place_settlements.py` copies it onto settlements |
| `Data/World/sundered_reach_resources.json` | `survey_land.py` (named deposits) |
| `Data/World/sundered_reach_sites.json` | Road directions for plot planning (development builds and editor) |

## Saving

| Section | Kind | Version | Holds |
|---|---|---|---|
| `DATowns` | world | 1 | Per town: region, faction, founded flag, founding people, days counted, last count day and sim time, empty-since day, the five averages, mood |

`Latest` (today's census) and `Land` are not saved: the next count fills `Latest`, and the settlement sets `Land` at begin play. `FDATownLedger::RestoreSaved` keeps the live land and faction of a town that registered before the save loaded. Buildings are saved by `DABuilding` (`DAStructures` world section), not here.

## Console and admin commands

| Command | Role | What it does |
|---|---|---|
| `da towns [filter]` (alias `settlements`) | Moderator | Every town as it is now: mood (or "not counted yet"), people (founded), idle, food days, starving, fields sown/total, coin |
| `da town <region>` (alias `settlement`) | Moderator | One town in full: faction, mood, founded with and days counted, empty since, people by trade, food in packs, fields, animals, coin, building goods, deaths and killed since the last count, averages, land (or "not surveyed"), and its own buildings by stage |
| `da refound <region>` | Developer, dev builds | Settles an emptied town again with its founding people |
| `da growtown <region> <days> [thriving \| steady \| failing \| empty]` | Developer, dev builds | Runs 1 to 100 days of a town's building work at once, as if it were doing that well. Works on a copy of the town's record; only buildings change. The settlement must be loaded |

Region names match exactly, with or without `Region_`, or by the only region containing the text. See [Admin Suite and Debugging](Admin-Suite-and-Debugging).

## Tests

Filter `DA.Livelihoods.Towns` (in `DATownTests.cpp` and `DATownPlotTests.cpp`):

| Test | Checks |
|---|---|
| `DA.Livelihoods.Towns.Census` | The census from live records: people per region and role, coin in purses, food in packs, the dead counted as deaths (and killings) once, fields |
| `DA.Livelihoods.Towns.DailyCount` | Count days run noon to noon, the same day is not counted twice, plain average at first, old days fade, missed days are not made up, a clock set back does not stop counts |
| `DA.Livelihoods.Towns.Mood` | Thriving, steady, strained (little food, or starving beside full larders), failing (half starving, half killed), empty |
| `DA.Livelihoods.Towns.Founding` | Register needs a region, founding needs people, an emptied town stays founded, registering again keeps history, resettling starts fresh, a pre-ledger world is founded by its first count |
| `DA.Livelihoods.Towns.Saving` | The `DATowns` section round trip (land comes from the settlement) and refusal of bad versions, extra bytes and duplicate towns |
| `DA.Livelihoods.Towns.Plots.Growth` | A steady town changes nothing, a thriving one stakes the nearest plot and finishes in four days, stops at half as many again, no builders no buildings, a lone carpenter is slower |
| `DA.Livelihoods.Towns.Plots.Decline` | Boards up the outermost house only, people coming back reoccupy, shrinking mid-build drops stakes then the half-built house, the hall last, ruins after a month, protected houses stay, unfounded towns left alone, resettled towns rebuild |
| `DA.Livelihoods.Towns.Plots.Ground` | Room to grow, always the same plots, nearest first with none in the middle or outside, no two plots touch, only plots across a road are marked |

## Known gaps and open work

- **Town growth uses no materials.** NPCs building their own houses draw logs, planks and stone from the town's new store, but the older growth pass (staking and boarding up houses) still uses none, and towns have no purses of their own.
- **Land is recorded but unused.** Fertility, field room and resources do not affect farms, growth or upgrades yet. Choosing upgrades per town is planned as a separate function (site, census and rules in; ranked choices out).
- **Rivers and lakes are not checked** when staking plots, and roads are straight lines from the site plan (absent in packaged builds).
- **NPCs do not move between towns**, and there are no births, so an emptied town can only be re-founded by `da refound` or `bRefillEmptyTowns`.
- **Ruins and gathering by NPCs** are later stages.
- **Partly loaded towns** (editor, away from the player) cannot see unloaded houses in the ground check.

## Related pages

- [NPC Simulation](NPC-Simulation) (founding, records)
- [Farms and Food](Farms-and-Food) (fields and animals the census counts)
- [Building](Building) (the structure record)
- [One-Year World Test](One-Year-World-Test)
- [World Time and Weather](World-Time-and-Weather)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- Source: [`Source/DALivelihoods/Public/Towns`](https://github.com/Raio-Core/DA/tree/master/Source/DALivelihoods/Public/Towns), design notes [`Docs/TDD/15-Living-Towns.md`](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/15-Living-Towns.md)
