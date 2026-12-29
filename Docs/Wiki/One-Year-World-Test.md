# One-Year World Test

`DA.Simulation.WorldYear` runs the whole Sundered Reach headless for one 96-day calendar year: every settlement founded the way the map founds it, the NPC simulation, the farms, food sharing and NPC market trading stepped together on one clock, with no actors, no players and no rendering. Season by season it reports who is alive, who is starving, how much food was eaten, farmed and stored, how many tools were made and how many farm animals are left, and it checks that coin and items are conserved. Its purpose is to make a tuning change that starts a famine or an extinction spiral show up as a failed test instead of three weeks into a live server.

The harness is test code only (`WITH_DEV_AUTOMATION_TESTS`) in `Source/DALivelihoods/Private/Tests/`: [`DAWorldYearHarness.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Tests/DAWorldYearHarness.h), [`DAWorldYearHarness.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Tests/DAWorldYearHarness.cpp), [`DAWorldYearSites.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Tests/DAWorldYearSites.cpp) and [`DAWorldYearTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Tests/DAWorldYearTests.cpp).

## How to run it

- Editor: Window > Test Automation, filter `DA.Simulation.WorldYear`.
- Command line (from your engine folder's `UnrealEditor-Cmd`): `-ExecCmds="Automation RunTests DA.Simulation.WorldYear;Quit" -unattended -nopause -nullrhi -nosound -stdout`.
- It is also part of the full `DA.` run (filter with the dot; plain `DA` also matches engine tests). See [Build and Test Guide](Build-and-Test-Guide).

The founded-world test logs one line per season through `FYearResult::Describe()`, so the test log doubles as a report.

## The tests

| Test | What it does | Fails on |
|---|---|---|
| `DA.Simulation.WorldYear.SitesFileFoundsEverySettlement` | Reads the site file, checks every site starts with people and has a unique region, founds them all and stops after one day | A site with no people, a repeated region, a site not founded, or any founder whose archetype is missing |
| `DA.Simulation.WorldYear.FoundedWorldSurvivesAYear` | The full year on the placed map, with each settlement's own farm, food sharing on, NPC trading on, no players | Conservation, or any survival check (below) |
| `DA.Simulation.WorldYear.YearIsDeterministic` | 6 sites, 30 days, run twice | Different end-state hash, or different season reports (alive, starving, food eaten, tools made, food held, grain held, units traded) |
| `DA.Simulation.WorldYear.CoarseStepMatchesServerStep` | 6 sites, 30 days, with 5-minute steps and with the server's 1-minute steps | Different numbers alive; starving differing by more than 15% of founders; meals per NPC per day differing by more than 15%; conservation in either run |

The step test allows the 15% band because many villagers hover at the two-day starving line while neighbours feed them a unit at a time, so a farm job or a shared meal landing minutes apart moves people across it while meals eaten match closely; a step that changed the story would move far more.

## Rules and numbers

### What the year runs with (`DAWorldYear::FConfig`)

| Setting | Default | Meaning |
|---|---|---|
| `StepSimSeconds` | 300 | Sim seconds per step. The server steps 60; the year test uses 300 so a year of the whole map runs in seconds. Needs and starvation are linear in time and every craft is input-bound, so the coarser step changes no outcome the checks look at (`CoarseStepMatchesServerStep` compares) |
| `Days` | 0 (= `DaysPerYear`, 96) | Sim days to run |
| `Time` | `FDAWorldTimeRules` defaults | The calendar for seasons (starts 08:00 on day 0, the spring equinox) |
| `bNpcTrading` | true | NPCs visit their region's market every `TradeIntervalSimHours`, as the subsystem does when `bNpcTradingEnabled` is on. Off by default in Project Settings; the test turns it on because a shared economy is the design and NPC records are saved now |
| `MarketLimits` | `FDANpcMarketLimits::Defaults()` | 20000 coin, 200 listed and 200 bid per item, per region per sim day |
| `FarmRules` | `FDAFarmRules::MakeDefaults()` | The shipped farm tuning |
| `FarmStepSimSeconds` | 1800 | Sim seconds between farm steps (time adds up between them). A farm job is at most one per NPC per 2 sim hours, so half an hour loses nothing a check sees |
| `bPlanFarms` | true | Each settlement gets the farm `ADASettlement` plans for itself (`FDASettlementPlanner::PlanFarm`) |
| `FieldsPerResident` / `HomesPerHenRun` | 2 / 2 | `ADASettlement`'s defaults |
| `bFoodSharing` | true | Neighbours share food, as `bNpcFoodSharing` does |
| `StarvingAfterSimHours` | 48 | An NPC counts as starving once Hunger has sat at zero this long (the archetypes' own death rule is separate and off) |
| `MaxSites` | 0 (= all) | Only the first N sites, for quick runs |

Derived numbers: 96 days x 86400 s / 300 s = 27,648 steps for the full year. Farms step every 6 steps. Sharing runs every `round(480 / step)` steps (2 steps, 600 sim seconds, at 300 s; 8 steps at 60 s, matching the server's up to 8 steps per frame). The NPC simulation uses time ratio 4.0 and world seed 20261217, as on the server.

### Founding

The harness reads `Data/World/sundered_reach_sites.json` (`LoadSites`: every site needs `id`, `kind`, `x` and `y`; `z` is optional; a site with no faction is Hearthcrown, as in the placing script). Each site is founded as `ADASettlement::SeedIfEmpty` does: region `Region_<id>`, roles from `DAWorldYear::GetFoundingRoles(kind)`, homes from `FDASettlementPlanner::PlanHomes` within `GetSettlementRadius(kind)` with `HomeSeed(Region, Faction)`, archetypes `DANpcArchetypePresets::MakeId(Faction, Role)`, then the settlement's farm and an empty regional market.

`GetFoundingRoles` mirrors the `PEOPLE` table in `scripts/editor/place_settlements.py`, and `GetSettlementRadius` mirrors `SETTLEMENT_RADIUS`. Keep them in step:

| Kind | Founders | Radius |
|---|---|---|
| hamlet | Labourer 2, Farmer 1, Cook 1, Carpenter 1 (5) | 2000 cm |
| village (and unknown kinds) | Labourer 3, Farmer 2, Cook 1, Carpenter 1, Tanner 1, Smith 1, Soldier 1 (10) | 3000 cm |
| town | Labourer 4, Farmer 2, Cook 2, Carpenter 1, Tanner 1, Smith 2, Soldier 3 (15) | 4500 cm |
| hold | Labourer 2, Farmer 2, Cook 1, Smith 1, Soldier 8 (14) | 3500 cm |
| city | Labourer 6, Farmer 3, Cook 3, Carpenter 2, Tanner 2, Smith 2, Soldier 6 (24) | 6000 cm |

The archetypes and items are the code presets, as on a fresh server with no assets replacing them.

**How many sites.** The CHANGELOG and TDD describe "all 43 Sundered Reach settlements". The test reads whatever the site file holds. On master the file lists 75 sites (30 hamlets, 26 villages, 12 towns, 4 holds, 3 cities) after the world terrain work added 31 settlements and the starting town Lower Brant (see [World Map and Terrain](World-Map-and-Terrain)). By the founding table that is 718 founders, 1,436 village fields and 380 hen runs with 1,520 hens. The 43-site file it was written against gave 391 founders by the current table and 208 hen runs. The result numbers in the History section below were all measured on the 43-site file.

### The step loop

Each step, in this order:

1. If the season changed, take the season report.
2. `FDANpcSimulation::Step` (needs, eating, crafting, starvation). Count food eaten, crafts (tools `Item_Pickaxe` and `Item_Axe`; weapons `Item_Dagger`, `Item_Spear`, `Item_Sword`) and starvation deaths.
3. Every sharing interval, `FDANpcSharing::ShareFood`.
4. Every farm interval (and at the very end), `FDAFarmSimulation::Step` with the time built up, in the current season. Count food farmed, farm jobs (events with an NPC, except owner changes), rotted crops and animals that died.
5. Market visits in ID order for each NPC whose `NextTradeSimTime` has come and whose archetype trades, through `FDANpcTrader::Visit` with the region's trade state and limits (the same as `UDANpcSimulationSubsystem::RunMarketVisits`). Count units bought.
6. Count living and starving NPCs, add NPC-days, and record the first day anyone starved and the first day half the living were starving.
7. Once a sim day, the conservation checks.

The calendar starts at 08:00, so the year's last few hours belong to next spring; a tail shorter than a day is folded into the last full season instead of being reported as a season nobody lived through.

### What each season reports (`FSeasonReport`)

| Field | Meaning |
|---|---|
| `Season`, `Day` | Season and the sim day the report was taken at |
| `Alive`, `Dead` | NPCs alive and dead |
| `Starving` | Living NPCs at zero Hunger for 48 sim hours or longer |
| `RegionsEmpty` | Regions with nobody left alive |
| `RegionsMostlyStarving` | Regions where more than half the living are starving |
| `FoodEaten`, `NpcDays` | Food units eaten this season and living-NPC sim days; meals per NPC per day = `FoodEaten / NpcDays` |
| `FoodFarmed` | Food units harvested or collected from farms this season |
| `FarmJobs`, `CropsRotted`, `AnimalsDied` | Farm jobs done, ripe crops that rotted, animals that died |
| `AnimalsHeld`, `PensEmpty`, `PensEmptyWhere` | Farm animals alive, pens with none left, and where ("Region_x 7, Region_y 2") |
| `ToolsMade`, `WeaponsMade` | Crafted this season |
| `FoodHeld`, `GrainHeld`, `ToolsHeld` | Units held by living NPCs, in market escrow or waiting in claims |
| `UnitsTraded` | Market fills this season |
| `UnitsShared` | Food units neighbours gave the hungry this season |

`FYearResult` adds: sites and founders, days, founding animals and pens, the season list, first starving day, half-starving day, starvation deaths, the two conservation flags with their error text, an FNV-1a hash of every NPC's ID, alive flag, coin, needs and inventory at the end (`StateHash`), and the real seconds the run took. The summary line reads, for example: "N sites, N founded, 96 days in X s. First starving NPC: day D. Half starving: never. Starvation deaths: 0." followed by one line per season.

### Hard failures

These are bugs, never balance problems, and are never report-only:

| Check | How |
|---|---|
| **Coin conservation**, every sim day | Total coin = NPC purses + market escrow + listing fees + sales tax + uncollected claims must equal the starting total; every market's `CheckInvariants` must hold |
| **Item conservation**, every sim day | Every item's count (NPC packs, the dead keeping theirs, market escrow, claims) must equal yesterday's plus the expected change from crafting (inputs out, outputs in), eating (one out), farming (harvested and collected in, fed out, slaughter yield in). Market visits must change nothing. The one allowance is a slaughter into a full pack, which places fewer units than the yield |
| **Determinism** | `YearIsDeterministic` |
| **Step size** | `CoarseStepMatchesServerStep` |

Farms are the one step allowed to create items: the land is where food comes from.

### Survival checks (`FSurvivalRules`)

Defaults in `DAWorldYearTests.cpp`. With `bReportOnly` false (the current setting) each breach is a test error naming its numbers and the season; with it true, a warning.

| Rule | Default | Error text |
|---|---|---|
| Four season reports | 4 | "the year produced N season reports, expected 4" |
| No settlement dies out | `RegionsEmpty == 0` every season | "N settlements died out" |
| `MaxStarvingShare` | 0.1 | "N of M living are starving, over 10%" |
| `MinMealsPerNpcDay` | 1.0 | "X meals per NPC per day, under 1.0" (staying fed takes about two; one is the floor of a famine) |
| `MinFlockShare` | 0.9 | "N farm animals left of M founded, under 90%, K died" (births count, so a healthy flock is well over 1) |
| `MaxEmptyPenShare` | 0.05 | "N of M pens stand empty, over 5%: Region_x 7, ..." (a run that dies out never refills by itself) |
| Grain stored | `GrainHeld > 0` every season | "no grain is stored anywhere" |
| `MinAliveShare` | 0.9 | "N of M founders alive after a year, under 90%" (at the end) |

**Warning only:** "Smiths made no tools ... ore comes only from players". A season with no tools made is logged as a warning and never fails, because NPCs cannot mine and ore comes only from players, so a year with no players runs smiths dry after spring. It stays a warning until NPCs can get ore without players.

The test logs "Survival checks: N breach(es)" at the end. The code's comment is the rule: loosening these hides a famine; fix the tuning instead.

## How it works

`DAWorldYear::RunYear(Config, Sites)` builds everything in memory:

| Piece | Type |
|---|---|
| Items, recipes and archetypes | `FYearWorld` (preset catalog plus every preset archetype) |
| NPCs | `FDANpcSimulation` |
| Farms | `FDAFarmSimulation` |
| Markets | one `FDARegionalMarket` per region, through `FDARegionalMarketPort` |
| NPC market bookkeeping | one `FDANpcRegionTradeState` per region |
| Counting | `FWorldCounter` (items and coin in packs, escrow, claims, fees and tax) |

It uses the same plain C++ cores the server runs, so the test measures the shipped rules. It does not run spoilage, bodies, quests, towns, battles or players.

## Server authority and replication

Not applicable: the harness is test code and runs no network.

## Data assets, settings and content

| Input | Used for |
|---|---|
| `Data/World/sundered_reach_sites.json` | The sites (`DAWorldYear::GetSitesFilePath`) |
| `DAWorldYear::GetFoundingRoles`, `GetSettlementRadius` | Must match `place_settlements.py` |
| Code presets (`DANpcArchetypePresets`, `DAItemPresets`) | Archetypes, items, recipes |
| `FDAFarmRules::MakeDefaults()`, `FDANpcMarketLimits::Defaults()` | Farm and market tuning |

Project Settings are not read: the test uses the code defaults, so a project-settings override on a server is not covered.

## Saving

Not applicable.

## Console and admin commands

None. Use the automation filter above.

## History

From the CHANGELOG and `Docs/TDD/07-NPC-Simulation.md`. All numbers are from the 43-site file.

| When | Change | What the year showed |
|---|---|---|
| Dec 20 2026 (confirmed by a local UE 5.9 run) | Test added; survival checks report-only | The placed map had no farms or farmers and NPCs cannot gather, so all 323 NPCs were at zero food by day 4.5 for the rest of the year. Nobody died only because starvation death is off. Smiths stopped making tools after spring. Farmers and labourers worked 7 to 18 in two-hour shift blocks and the farm step only gave jobs to idle NPCs, so field work happened only in the evening (with shifts off for those roles, farm jobs went up five times). Farm food stayed in the packs of whoever grew it; presets bought only meat, so others starved beside about 9,900 stored food units in winter; no grain was stored into winter |
| NPC food economy, first fixes | Buy whatever food the market has; presets trade for needs; farmers and labourers drop shift blocks | Farm scenario meals per NPC per day by season: 0.83, 0.52, 0.42, 0.11 became 1.50, 1.05, 0.82, 0.31. Units traded in spring 69 became 3,291. Still, by winter 366 of 389 starved beside 5,663 stored food units and trade stopped: soldiers, smiths and carpenters earn nothing from other NPCs, so their coin ran out (a soldier had 39 coins left by day 15). Open question: wages, or neighbours sharing food without coin |
| Dec 22: food sharing and settlement farms | `FDANpcSharing` (no coin) chosen over wages; `bPlanFarm`; farmers founded | Placed world: 1.53, 1.23, 1.16, 0.24 meals per NPC per day; starving at season ends 62, 166, 104 and 389 of 389. Winter failed: only turnips grew, every unit grown was eaten the same season (160 food units held at autumn's end), and 705 hens died in spring with no spare grain |
| Dec 22: winter tuning | Yields x4, winter cabbages, `MaxFoodListed` (presets 3), cheapest meal, farm-food price hints; survival checks fail the test again | At x3 most villages ran out in late winter; at x3.5, 169 of 389 were starving at year's end. With x4: starving 0 at every season's end, 2.8 to 3.1 meals per NPC per day, 16,924 food units left at year's end. Without the listing cap the harvest sat unsold in escrow (9,800 units in midwinter). 568 hens still died in spring, which the checks did not yet cover. Tools made stayed a warning |
| Dec 22: hens through the year | Forage shares (0.5, then 0.35 in winter), full troughs at founding, neighbour feeding (`NeighbourFeedKeepsFood` 6), winter flocks (`WinterFlockShare` 0.65); flock and empty-pen checks added | First run (before winter forage and winter flocks): spring to autumn passed, but 14 of 208 hen runs stood empty at winter's end. A rough model outside the engine pointed at the two holds (7 runs each, 3 field workers for 13 people) running out of feed in winter. The fixes were recorded as not yet confirmed by the year test when written |

The CHANGELOG's own entry for the test still says the survival checks are report-only; that was true when it was added and changed with the winter tuning (`bReportOnly` is false on master).

## Known gaps and open work

- **The site count moved.** The test now founds 75 sites (718 founders), not 43; every recorded result is from the 43-site file. A fresh local run on master is needed to know whether the expanded world (39 Saltgrass sites, new holds and cities) passes the survival checks.
- **The hen fixes are unconfirmed** by a recorded year-test run.
- No ore dug and no tools made are now failures, not warnings: settlements have village iron seams and woodlots, so smiths can make tools without players.
- **Not covered:** spoilage (NPC stock does not spoil by default), bodies, quests, town growth, battles, and anything players bring or take.
- **Project Settings are not read**, so server overrides of farm, market or sharing settings are not tested here.
- **Keep the founding table in step** with `place_settlements.py` by hand; nothing checks that the two agree.

## Related pages

- [NPC Simulation](NPC-Simulation)
- [Farms and Food](Farms-and-Food)
- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [Living Towns](Living-Towns)
- [Build and Test Guide](Build-and-Test-Guide)
- Design notes: [`Docs/TDD/07-NPC-Simulation.md`](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/07-NPC-Simulation.md) (section "One-year world test"), [`CHANGELOG.md`](https://github.com/Raio-Core/DA/blob/master/CHANGELOG.md)
