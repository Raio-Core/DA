# Farms and Food

Farming is where the NPC world's food comes from. Village fields and household plots grow wheat, turnips and cabbages; hen runs, pig sties and goat folds give eggs, milk and meat. NPCs sow, tend and harvest, feed their animals from their own stores, collect produce and slaughter when food runs short, and everything they grow lands in their packs as the same shared items players use. Neighbours then share food with the hungry for free, and NPCs sell what they can spare on the regional market. The code lives in `Source/DALivelihoods/{Public,Private}/Farming/`, with food sharing and trading in `DASimulation`.

Everything is plain data stepped on the world clock. No actor is spawned for a crop or an animal; placed markers only tell the server where sites are.

## How it plays

1. **Every settlement plans its own farm.** At begin play each `ADASettlement` registers village fields (two per founder by default) east of its centre and a hen run of four hens beside every second home, with no markers needed. Designers can also place `DA Farm Plot` and `DA Animal Pen` markers by hand.
2. **Field workers work the village fields.** Farmers and labourers sow each field in its sowing season, tend it when the weeds come back, and harvest it when ripe. A ripe crop left three sim days rots.
3. **Households keep their own sites.** A household plot or pen belongs to the nearest home and is worked by that family. When the owner dies it passes to the spouse, then the eldest child, then a parent; with nobody left, the nearest neighbour takes it on.
4. **Animals need feeding.** NPCs top up a pen's trough from their own grain, turnips and cabbages. Hens find part of their food themselves. Fed, grown hens lay an egg a day and goats give milk, which NPCs collect. Unfed animals die after a few days. A fed, grown pair breeds while there is room.
5. **Winter is lean.** Most crops stand still in winter; turnips and cabbages keep growing. From autumn, households thin their flocks to about two thirds of a pen and stop breeding until spring, so the feed lasts.
6. **Food goes where it is needed.** Harvests go into the worker's pack. NPCs eat from their packs; a hungry neighbour with nothing gets a unit handed over for free; farmers list a few of each food on the market and keep the rest, and buyers pick the cheapest meal on offer. Cooks bake bread from grain.

## Rules and numbers

All numbers below are the built-in defaults from `FDAFarmRules::MakeDefaults()` in [`DAFarmSimulation.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Farming/DAFarmSimulation.cpp) and the struct defaults in [`DAFarmTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Farming/DAFarmTypes.h). Time is sim hours on the world clock (4 sim hours per real hour at the default ratio; a sim day is 6 real hours).

### Crops (`FDACropSpec`)

| Crop | Yield item | `BaseYield` | `GrowSimHours` | Sown in | Grows in winter |
|---|---|---|---|---|---|
| `Crop_Wheat` | `Item_Grain` | 32 | 192 (8 days) | spring, autumn (winter wheat) | no |
| `Crop_Turnip` | `Item_Turnip` | 24 | 120 (5 days) | spring, summer, autumn | yes |
| `Crop_Cabbage` | `Item_Cabbage` | 20 | 144 (6 days) | spring, summer, autumn | yes |

Nothing can be sown in winter (`CanSowIn` returns false). Struct defaults for a new crop spec are `BaseYield` 6, `GrowSimHours` 144, spring and summer sowing, no winter growth.

The yields were raised to four times their first values with the one-year world test: at a quarter of these, every village starved by midwinter; at three times, most villages ran out in late winter; at 3.5 times, 169 of 389 NPCs were starving at year's end (CHANGELOG and `Docs/TDD/07-NPC-Simulation.md`).

### Growing (`FDAFarmRules`)

| Setting | Default | Meaning |
|---|---|---|
| `CareDecayPerSimHour` | 1/24 | Care (weeding, watering) wears off this fast; tending sets it back to 1 |
| `TendBelowCare` | 0.6 | Plots below this care get tended |
| `MinCareGrowth` | 0.4 | Growth speed of an untended plot, as a share of full speed |
| `MinCareYield` | 0.5 | Yield of a plot ripened with no care, as a share of `BaseYield` |
| `RipeRotSimHours` | 72 | A ripe crop left this long rots and the plot goes fallow |

Formulas (per chunk of time, `GrowPlots`):

```
growth += hours / GrowSimHours x lerp(MinCareGrowth, 1, care)
care   -= CareDecayPerSimHour x hours        (never below 0)
yield   = max(1, round(BaseYield x lerp(MinCareYield, 1, average care over the season)))
```

A dormant crop (winter, not hardy) neither grows nor loses care, and nobody tends it. Starting from a fresh tend at care 1, care drops below 0.6 after 0.4 x 24 = 9.6 sim hours. A perfectly tended wheat field yields 32 grain; a neglected one 16. Harvested units that do not fit in the worker's or owner's pack are left in the field.

### Animals (`FDAAnimalSpec`)

| Kind | Produce | Every | Matures | Feed per day | Forage (outside winter / winter) | Starves to death after | Breeds every | Slaughter yield |
|---|---|---|---|---|---|---|---|---|
| Chicken | 1 `Item_Egg` | 24 h | 144 h (6 days) | 0.5 | 0.5 / 0.35 | 96 h | 144 h | 1 `Item_RawMeat` |
| Pig | none | | 288 h (12 days) | 2 | 0 / 0 | 144 h | 240 h | 6 `Item_RawMeat`, 1 `Item_Hide` |
| Goat | 1 `Item_GoatMilk` | 24 h | 240 h (10 days) | 1 | 0 / 0 | 144 h | 288 h | 3 `Item_RawMeat`, 1 `Item_Hide` |

Feeding per chunk (`LivePens`), oldest animal first:

```
need = FeedPerSimDay x (1 - forage share) x hours / 24
```

If the trough holds `need`, it is taken and the animal's starving timer resets; otherwise the trough is emptied and the timer grows. Foraging stretches feed but never replaces it: an empty trough still starves an animal. Worked numbers: a hen eats 0.25 feed points a day from the trough outside winter and 0.325 in winter; four hens use 1.0 to 1.3 points a day.

Other pen rules:

- Young animals eat but give nothing and are never slaughtered.
- Produce accumulates in the pen's `Stored` list until collected. A pen stops gathering produce at 10 waiting units per animal (`MaxStoredPerAnimal`).
- Breeding: the first kind in pen order with two or more fed, grown animals breeds one young every `BreedEverySimHours`, while the pen is below its flock limit. Without a breeding pair the timer resets.

### Feed

| Item | Feed points per unit |
|---|---|
| `Item_Grain` | 1.0 |
| `Item_Turnip` | 1.0 |
| `Item_Cabbage` | 0.75 |

| Setting | Default | Meaning |
|---|---|---|
| `FeedStorePerAnimal` | 3 | A full trough holds 3 points per animal; the household tops it up below half |
| `NeighbourFeedKeepsFood` | 6 | A field worker fills a neighbour's household trough only from food beyond 6 units of its own (negative = never) |

A neighbour steps in when a household trough is below 35% of full (`NeighbourFeedsBelow`, a constant in `DAFarmSimulation.cpp`).

### Flocks and slaughter

| Setting | Default | Meaning |
|---|---|---|
| `SlaughterWhenMealsBelow` | 2 | A household slaughters when its head holds fewer than this many food units |
| `WinterFlockShare` | 0.65 | From autumn, a pen is kept at this share of capacity (1 = full all year) |

`FlockLimit(Capacity, Season)` is the full capacity in spring and summer, and in autumn and winter `max(2, floor(Capacity x 0.65))`, never above capacity. For an 8-place pen that is 5. A pen is overstocked at capacity, or above the flock limit. Slaughter rules:

- A breeding pair (2 grown animals of the kind) is always kept.
- Kinds with no slaughter yield are never slaughtered.
- Layers and milkers (hens, goats) are slaughtered only to make room, never for a meal. Pigs are slaughtered when the household runs short or the pen is overstocked.
- The oldest grown animal that qualifies goes first.

### Who works where

| Setting | Default | Meaning |
|---|---|---|
| `FieldWorkerRoles` | Farmer, Labourer | Roles that work village sites |
| `WorkRadius` | 20000 cm | NPCs only work sites in their home region within this distance of home |
| `OwnerSearchRadius` | 3000 cm | An unowned household site binds to the nearest living home within this distance |
| `SimHoursPerJob` | 2 | An NPC does at most one farm job per 2 sim hours |

`CanWorkSite`: the NPC's home region must match the site's region (if the site has one), its home must be within `WorkRadius`, and then either it is a member of the owner's household (owner, spouse, parents, children, living only) for a household site, or its archetype role is a field worker role for a village site. The role is read from the preset archetype ID (`DANpcArchetypePresets::GetRole`), so custom archetype assets need a `RoleOf` override to farm village fields.

### Choosing a job

Each farm chunk, every living NPC that is not resting and whose job timer has run out picks its best-scoring job (`DoBestJob`). Only NPCs who are idle take any job; an NPC that is crafting or on a shift block only leaves it for a food job when hungry (Hunger below 0.4).

| Job | Base score | Condition | Food job |
|---|---|---|---|
| Feed (own or village pen) | 3, or 5 if any animal is starving | Trough below half of `FeedStorePerAnimal x animals`, and the NPC holds feed | no |
| Feed (a neighbour's household pen) | 2.75 | Field worker, trough below 35% of full, spare food beyond `NeighbourFeedKeepsFood`, gives only the spare | no |
| Harvest | 3 | Plot is ripe | yes |
| Slaughter | 2.5 | Household short of food or pen overstocked, and an animal qualifies | yes |
| Collect | 2 | Pen has stored produce | yes |
| Sow | 1.5 | Plot is fallow and its crop can be sown this season | no |
| Tend | 1 | Plot is growing, care below 0.6, not dormant | no |

Bonuses: +0.5 for the NPC's own household site; +2 for a food job when the NPC is hungry. The highest score wins; ties keep the first found (pens before plots, each in key order). Doing a job sets the next job time 2 sim hours later and records where the NPC worked.

What each job does:

- **Feed:** moves feed items from the NPC's pack to the trough, best feed first, up to a full store. The household gives what it has; a neighbour only its spare.
- **Collect:** moves stored produce into the worker's pack, or the household owner's if the worker's is full.
- **Slaughter:** removes the animal and puts its yield in the worker's or owner's pack.
- **Sow:** state Growing, growth 0, care 1.
- **Tend:** care back to 1.
- **Harvest:** the yield formula above, into the worker's or owner's pack; the plot goes fallow.

### Food sharing, listing and buying

Farming only fills packs. Three rules in `DASimulation` move the food on:

| Rule | Where | Default | What it does |
|---|---|---|---|
| Food sharing | `FDANpcSharing::ShareFood`, setting `bNpcFoodSharing` | on | Once per server frame, each hungry NPC (Hunger below 0.4) holding no food takes one unit from a neighbour in its home region who holds more than its own stock (`DecayPerSimHour x FoodStockSimHours`, 1.0 hunger with presets). No coin moves |
| Listing cap | `FDANpcTradePolicy::MaxFoodListed` | 0 (presets 3) | An NPC keeps at most this many of each food it eats listed on the market; the rest stays in its pack for neighbours |
| Cheapest meal | `FDANpcTrader::BuildNeedGoods` | | When trading for needs, an NPC buys the food with the best ask per unit of hunger restored, not always the first on its menu |
| Price hints | preset `PriceHints` | grain 1, turnip 1, cabbage 2, egg 1, goat milk 2, bread 3 | What farm food is worth to every NPC before the market says otherwise |

Market trading itself is off unless `bNpcTradingEnabled` is set (see [Regional Markets and Coin](Regional-Markets-and-Coin)). Sharing works without it.

### Food items

From `DAItemPresets.cpp` (code presets; a real asset with the same ID wins). All carry the `Item.Food` tag.

| Item | Name | Stack | Spoils after | Hunger for NPCs |
|---|---|---|---|---|
| `Item_Grain` | Grain | 50 | does not spoil | 0.15 |
| `Item_Turnip` | Turnip | 30 | 480 h (20 days) | 0.30 |
| `Item_Cabbage` | Cabbage | 20 | 240 h (10 days) | 0.35 |
| `Item_Egg` | Egg | 30 | 336 h (14 days) | 0.30 |
| `Item_GoatMilk` | Goat Milk | 10 | 48 h | 0.30 |
| `Item_Bread` | Loaf of Bread | 20 | 96 h (4 days) | 0.55 |
| `Item_RawMeat` | Raw Meat | 20 | 24 h, into `Item_SpoiledMeat` | 0.25 |

`Recipe_BakeBread`: 3 `Item_Grain` to 2 `Item_Bread`, 5 seconds, at a hearth. Preset cooks have it as their third work recipe after roasting and salting meat.

Spoilage applies to player inventories. NPC stock does not spoil unless DarkAge Livelihoods > `bSpoilNpcStock` is turned on (default off), so farm food in NPC packs keeps (see [Livelihoods and Jobs](Livelihoods-and-Jobs)).

## How it works

### Pieces

| Type | File | What it is |
|---|---|---|
| `FDACropSpec`, `FDAAnimalSpec`, `FDAFeedItem`, `FDAFarmRules` | [`DAFarmTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Farming/DAFarmTypes.h) | Tuning |
| `FDAFarmPlot`, `FDAFarmAnimal`, `FDAAnimalPen` | same | Site state as plain data |
| `EDAFarmOwnership` | same | Village or Household |
| `EDACropState` | same | Fallow, Growing, Ripe |
| `FDAFarmEvent`, `EDAFarmEventType` | same | Sowed, Tended, Harvested, CropRotted, Fed, Collected, Slaughtered, AnimalBorn, AnimalDied, OwnerChanged |
| `FDAFarmSimulation`, `FDAFarmStepContext` | [`DAFarmSimulation.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Farming/DAFarmSimulation.h) | All sites and the rules; plain C++, deterministic |
| `UDAFarmSubsystem` | [`DAFarmSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Farming/DAFarmSubsystem.h) | Server world subsystem that steps the farms |
| `UDAFarmSettings` | [`DAFarmSettings.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Farming/DAFarmSettings.h) | Project Settings > Game > DarkAge Farming |
| `ADAFarmSiteMarker`, `ADAFarmPlotMarker`, `ADAAnimalPenMarker`, `FDAPenStock` | [`DAFarmMarkers.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Farming/DAFarmMarkers.h) | Placeable sites |
| `DAFarmPersistence` | [`DAFarmPersistence.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Farming/DAFarmPersistence.h) | The `DAFarms` save section |
| `FDASettlementPlanner::PlanFarm` | [`DASettlement.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Settlements/DASettlement.h) | A settlement's own fields and hen runs |

### A farm pass

```mermaid
flowchart TD
    T[Timer every PassRealSeconds] --> W[World hours since last pass, max 48]
    W --> S[FDAFarmSimulation::Step, split into chunks of at most 1 sim hour]
    S --> G[GrowPlots]
    G --> L[LivePens: feed, starve, produce, breed]
    L --> O[ResolveOwners: household sites to heirs]
    O --> J[RunJobs: each NPC's best job]
    J --> E[OnFarmEvent for each event]
```

`UDAFarmSubsystem::RunPass` runs every `PassRealSeconds` (5 real seconds). It reads the world clock through `DALivelihoodTime::GetWorldHours` (the NPC simulation's clock when running), steps the farm by the time since the last pass (capped at 48 sim hours so a long hitch does not run a season in one frame), in the current season, against the live NPC records. A step longer than one sim hour is split into chunks of at most 3600 sim seconds (`MaxChunkSeconds`). The season comes from the world environment actor's world seconds (`FDAWorldTime::SeasonAt`), or `SeasonWithoutEnvironment` on maps without one.

Sites are kept sorted by key and NPCs are processed in ID order, with no randomness, so the same data always gives the same result.

### Owners and inheritance

`ResolveOwners` runs every chunk for household sites whose owner is missing or dead. The heir is the first living NPC in this order: spouse, children by ascending ID (eldest first), parents. With nobody, the nearest living NPC of the site's region whose home is within `OwnerSearchRadius` takes it on (this is also how a new site first binds to a home). A change raises `OwnerChanged`.

### Where food goes

Harvests, eggs, milk and slaughter yields go through `GiveToHousehold`: first into the worker's own `FDAInventory`, then the household owner's for whatever did not fit, all-or-nothing per item first and then one at a time. Feed comes out of the worker's pack. Everything uses the shared inventory rules on the NPC records (`FDANpcSimulation::GetMutableInventory`), so no body has to be near a player.

### Settlement farms (`PlanFarm`)

`ADASettlement::BeginPlay` with `bPlanFarm` on calls `FDASettlementPlanner::PlanFarm` with the same homes `SeedIfEmpty` founds into (`PlanHomes` with `HomeSeed(Region, Faction)`), and registers the results with `UDAFarmSubsystem`:

| What | Rule |
|---|---|
| Number of fields | `max(1, ceil(homes x FieldsPerResident))`, 0 with no homes. `FieldsPerResident` default 2 |
| Field keys | `<Region>_Field<NN>` (two digits, from 00) |
| Field layout | Rows of ten, 300 cm apart, starting 1500 cm east of the centre and 1350 cm south: `Centre + (1500 + 300 x (i / 10), -1350 + 300 x (i % 10), 0)` |
| Field crops | Wheat, turnip, cabbage in turn by index |
| Field ownership | Village |
| Hen runs | One at every `HomesPerHenRun`-th home (default 2), at the home's location |
| Hen run keys | `<Region>_HenRun<NN>` |
| Hen run contents | Capacity 8, trough 12 feed points (three per hen), 4 chickens aged 240 sim hours (grown) |
| Hen run ownership | Household, no owner: the farm step binds each to the nearest living home |

Example: a village of 10 founders gets 20 fields and 5 hen runs with 20 hens. Registering a site that already exists (after loading a save) keeps its saved crop and animals and only updates its location.

### Placed markers

`ADAFarmSiteMarker` is the abstract base. Its box shows the site's extent in the editor; meshes (fences, furrows, a coop, crop stages) are added in a Blueprint child. On the server at begin play the marker registers its site by key. The marker holds no state of its own.

| Marker | Display name | Defaults |
|---|---|---|
| `ADAFarmPlotMarker` | DA Farm Plot | `Ownership` Village, `CropId` `Crop_Wheat`, `bStartSown` true (a fresh world starts the plot Growing at growth 0.25 and care 1) |
| `ADAAnimalPenMarker` | DA Animal Pen | `Ownership` Household, `StartingStock` 4 grown Chickens (`FDAPenStock`: `Kind`, `Count`, `bStartGrown`), `Capacity` 8, `StartingFeedPerAnimal` 2 |

- The site key is `Farm_` plus the marker's `SiteGuid` (made once when placed; `PostDuplicate` gives a duplicated marker a new one). Do not copy a `SiteGuid` by hand.
- `Region` is optional; empty uses the nearest `ADASettlement`'s region (`ResolveRegion`).
- Starting stock and sowing are used only when the world has no save for that site.

To place farms by hand:

1. Place an `ADASettlement` for the village if there is none.
2. Drag **DA Farm Plot** into the level for each field strip or cottage patch, scale the box, set `Ownership` (Village for common fields, Household for a patch by a house) and `CropId`.
3. Drag **DA Animal Pen** next to a house for a coop or sty; set `StartingStock`, `Capacity` and `Ownership`.
4. For looks, make a Blueprint child of either marker. Purchased pack meshes stay in `Content/ThirdParty` and out of git; commit only the Blueprint you place.

### Hooks for other systems

| Hook | What it gives |
|---|---|
| `UDAFarmSubsystem::GetCurrentWorkSite(NpcId, OutLocation)` | Where an NPC did a farm job in the last 2 sim hours, for bodies to walk to |
| `UDAFarmSubsystem::OnFarmEvent` | Every farm event after each pass (server) |
| `GetPlot(SiteKey)`, `GetPen(SiteKey)` | Copies of a site, for UI, debug or visual crop stages (`Growth`, `State`) |
| `GetFarms()`, `GetRules()` | Native read access (the town census counts fields, sown fields and animals) |
| `FDAFarmSimulation::GetRecentWorkSite` | Used by the town census to count someone who farmed in the last day as not idle |

## Server authority and replication

- `UDAFarmSubsystem::ShouldCreateSubsystem` returns false on clients (`NM_Client`): farms never exist there.
- Nothing is reachable from an RPC. Pen produce (`Stored`) is never handed to a client directly.
- The farm writes NPC inventories through the same server-only record access the market visit uses.
- Markers replicate nothing farm-related; a Blueprint child that wants to show crop stages must get them from the server some other way (not built).

## Data assets, settings and content

### Project Settings > Game > DarkAge Farming (`UDAFarmSettings`)

| Setting | Default | Meaning |
|---|---|---|
| `bFarmingEnabled` | true | Off = sites stay as they are and no NPC farms |
| `PassRealSeconds` | 5.0 | Real seconds between farm passes (minimum 0.5) |
| `SeasonWithoutEnvironment` | Spring | Season used when the level has no world environment actor |
| `Rules` | `FDAFarmRules::MakeDefaults()` | Every crop, animal, feed and job number above |

`GetEffectiveRules` fills any empty list (`Crops`, `Animals`, `FeedItems`, `FieldWorkerRoles`) from the built-ins, so clearing a list in the editor does not break farming.

### Settlement farm settings (on each `ADASettlement`, Settlement > Farm)

| Setting | Default |
|---|---|
| `bPlanFarm` | true |
| `FieldsPerResident` | 2.0 |
| `HomesPerHenRun` | 2 |

### Preset archetypes and farming

- Every preset archetype eats farm food (bread, eggs, milk, cabbage, turnip, grain) and trades for its needs with `MaxFoodListed` 3.
- Farmers start with 6 grain and 80 coin and have no shift blocks, so they are free for farm jobs all day. Labourers have no shift blocks either.
- `place_settlements.py` founds 1 to 3 farmers per settlement by size (hamlet 1, village 2, town 2, hold 2, city 3).

## Saving

| Section | Kind | Version | Holds |
|---|---|---|---|
| `DAFarms` | world | 1 | Every plot (key, ownership, region, location, owner, crop, state, growth, care, care sum and samples, ripe hours) and every pen (key, ownership, region, location, owner, capacity, animals with age, produce and starving hours, feed, stored produce, breed timer) |

Saved in the server's world checkpoint next to the NPCs. Reading checks every value and refuses a damaged section without touching live state (caps: `MaxSites` 20000, `MaxAnimalsPerPen` 512). `FDAFarmSimulation::RestoreSaved` matches sites by key: a saved site whose marker or settlement registered first overwrites that site's state but keeps the live location, region (and capacity for pens); saved sites with no live match are kept as saved for markers that register later.

## Console and admin commands

There are no farm-specific console commands. `da town <region>` shows a town's fields, fields sown and animals (from the town census), and `da inspect` can show an NPC's pack. `UDAFarmSubsystem::RunPass` is public for debugging.

## Tests

`Automation RunTests DA.Simulation.Farming` (in `DALivelihoods/Private/Tests/DAFarmingTests.cpp`):

| Test | Checks |
|---|---|
| `FieldIsTendedAndHarvestedIntoInventory` | A field cycle from sowing to harvest, with the yield in the worker's pack |
| `WinterStopsMostCrops` | Dormant crops in winter, hardy crops growing |
| `HouseholdSharesAndInheritsItsPlot` | Household members work the plot; it passes to the heir |
| `HensLayWhenFedAndStarveWhenNot` | Laying when fed, death when the trough stays empty |
| `GrainFeedsHensAndEggsFeedTheFamily` | Grain to hens to eggs to a meal |
| `PigsAreSlaughteredWhenFoodRunsShort` | Slaughter when short, keeping a breeding pair |
| `ForagingStretchesFeedLessInWinter` | Forage shares outside and in winter |
| `FlocksAreThinnedForWinter` | Winter flock limit, slaughter down to it, no breeding above it |
| `FieldWorkersFeedNeighboursHensFromSpare` | Neighbour feeding from spare food only |
| `SaveRoundTripAndRejectsBadData` | The `DAFarms` section |

The whole food economy is exercised by `DA.Simulation.WorldYear.*` (see [One-Year World Test](One-Year-World-Test)) and the sharing and cheapest-meal rules by `DA.Simulation.Trade.*`.

## History

From the CHANGELOG and `Docs/TDD/07-NPC-Simulation.md`:

1. **First farms.** Fields, plots, pens, the Farmer role and farm food on every archetype's menu.
2. **The year test finds a famine.** With no farms or farmers on the placed map, every NPC was at zero food by day 4.5. With farms, shift blocks kept farmers out of the fields until evening, and food stayed in the packs of whoever grew it.
3. **First fixes.** NPCs buy whatever food their market has; presets trade for needs; farmers and labourers drop shift blocks. Farm scenario meals per NPC per day by season went from 0.83, 0.52, 0.42, 0.11 to 1.50, 1.05, 0.82, 0.31.
4. **Food sharing and settlement farms.** `FDANpcSharing` (no coin, chosen over wages) and `bPlanFarm`. Placed world: 1.53, 1.23, 1.16, 0.24 meals per NPC per day; winter still failed (only turnips grew, autumn left 160 food units, 705 hens died in spring).
5. **Winter tuning.** Yields x4, winter cabbages, `MaxFoodListed`, cheapest meal, price hints. Placed world: nobody starving at any season's end, 2.8 to 3.1 meals per NPC per day, 16,924 food units left at year's end; 568 hens still died in spring.
6. **Hens through the year.** Forage shares, full troughs at founding, neighbour feeding, winter flocks. The year test now fails if the flock drops under 90% of its founding size or more than 5% of hen runs stand empty at any season's end. The TDD notes this change was not yet confirmed by a year-test run when written.

## Known gaps and open work

- **Bodies do not walk to the fields.** `GetCurrentWorkSite` exists, but NPC body errands do not use it yet; farm work shows as idle wandering or a work spot.
- **No visual crop stages or animal actors.** Markers show nothing unless a Blueprint child adds meshes, and there is no client feed of plot state.
- **Custom archetype assets do not count as field workers** unless their ID parses as a preset role or a `RoleOf` override is supplied.
- **Harvest overflow is lost** when both the worker's and the owner's packs are full.
- **Town land (fertility, field room) does not affect yields yet.**
- **Players cannot farm.** Sites are NPC-only.
- Hens: the year test on master keeps every hen run alive all year (2,660 hens founded, 1,900 at year's end, as reported on the iron seam pull request, #213, from a stand-in build). Confirm with a run in Unreal on the 75-site world.

## Related pages

- [NPC Simulation](NPC-Simulation) (needs, eating, sharing, presets)
- [One-Year World Test](One-Year-World-Test)
- [Living Towns](Living-Towns) (the census counts fields and animals)
- [Livelihoods and Jobs](Livelihoods-and-Jobs) (spoilage)
- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- Source: [`Source/DALivelihoods/Public/Farming`](https://github.com/Raio-Core/DA/tree/master/Source/DALivelihoods/Public/Farming), design notes [`Docs/TDD/14-Farming.md`](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/14-Farming.md)
