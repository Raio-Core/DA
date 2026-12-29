# NPC Simulation

The `DASimulation` module is the server-side living world of DarkAge. Every NPC is a plain data record that the server steps forward at a fixed rate, whether or not a player is anywhere near. NPCs get hungry, eat, rest, work their trade and die for good, and they do it with the same item definitions, recipes and inventory rules that players use, so they produce and consume inside the same economy. Bodies, greetings, farms, towns, markets and quests all read from these records; nothing else owns an NPC.

This page covers the core: records, needs, archetypes, the clock, work shifts, naming, founding, sharing and saving. Memories, rumour and families have their own page, and so do farming, towns, livelihoods and bodies (see [Related pages](#related-pages)).

## How it plays

From a player's point of view, the world keeps living while they are away:

1. **Each settlement is founded once.** When the server first runs a map with `ADASettlement` actors, every region nobody has ever lived in gets its founding population (carpenters, smiths, tanners, cooks, labourers, farmers and soldiers). Each NPC gets a generated name from its faction's naming list, a home point near the settlement centre, starting coin and a small kit.
2. **NPCs keep a daily rhythm.** Hunger and tiredness grow over sim time. A hungry NPC eats the best food it holds. A tired NPC goes home and rests until it has recovered. A crafter with materials works its recipes. During shift hours (07:00 to 18:00 on the world clock by default, soldiers 06:00 to 20:00) an NPC with nothing to craft still goes to its work spot and works there in two-hour blocks.
3. **Time runs at 4:1.** Four sim seconds pass per real second, so a sim day is six real hours and the 96-day calendar year is 24 real days. The NPC day follows the same clock as the sun the players see.
4. **Food moves between neighbours.** A hungry NPC with nothing to eat is handed a unit of food by a neighbour who has more than they need. No coin changes hands. NPCs also buy and sell on their region's market when NPC trading is switched on.
5. **Death is permanent.** An NPC killed by a player, by a battle or by starvation (if that is switched on for its archetype) stays dead. Its record is kept so relatives can grieve and rumours can still point at it. Nobody is ever revived, and a town whose people have all died stays empty.
6. **What you see is a view.** Near players, the server spawns a body (`ADASimulationNpc`) for each living NPC. The body walks to wherever the record says the NPC is (home, work, market, wandering) but never changes the record. Talking to a body opens dialogue built from that NPC's needs and memories.

## Rules and numbers

### Time

| Setting | Default | Source | Meaning |
|---|---|---|---|
| `TimeRatio` | 4.0 | `UDASimulationSettings`, `Config/DefaultGame.ini` | Sim seconds per real second. A sim day lasts 24 / 4 = 6 real hours. |
| `StepSimSeconds` | 60.0 | same | Length of one fixed step. The simulation never sees a variable delta. |
| `MaxStepsPerFrame` | 8 | same | Most steps run in one server frame. Time beyond that is dropped and counted. |
| `FDAWorldTimeRules::StartHour` | 8 | `DAWorldTime.h` | A new world starts at 08:00 on the world clock. |
| `FDAWorldTimeRules::StartDayOfYear` | 0 | same | Day 0 is the spring equinox. |
| `FDAWorldTimeRules::DaysPerYear` | 96 | same | Four seasons of 24 days each (6 real days per season at 4:1). |

`FDASimClock` (plain C++) gathers real time multiplied by the ratio and releases it in steps of exactly `StepSimSeconds`. At 4:1 and 60 s steps, 15 real seconds make one step. After a hitch, at most `MaxStepsPerFrame` steps run and the rest goes into `GetDroppedSimSeconds()`, so a breakpoint or a slow frame makes the world run a little behind instead of freezing the server while it catches up. Negative or non-finite real time counts as 0. `Configure` clamps bad values: ratio at least 0, step at least 1 sim second, max steps at least 1.

The admin command `da timescale` changes the ratio while running through `ADAWorldEnvironment::AdminSetTimeRatio`, which calls `UDANpcSimulationSubsystem::SetTimeRatio` (0 pauses the world).

### One shared world clock

NPC schedules do not keep their own hour. `FDANpcSimContext::HourAt(SimTime)` converts sim seconds to an hour of day using `CalendarOffsetSeconds`, which the subsystem sets every step as:

```
CalendarOffsetSeconds = WorldTimeRules.ToCalendarSeconds(0) + WorldClockOffsetSeconds
```

`ToCalendarSeconds(0)` adds the calendar's start hour and day. `WorldClockOffsetSeconds` is the world clock's lead over sim time, pushed in by `ADAWorldEnvironment` through `SetWorldClockOffset` whenever an admin skip (`da skip`, `da time`) or a restored save moves the world clock without running the simulation. If the offset jumps by more than one sim step, `FDANpcSimulation::EndShiftWork` stops every block of shift work under way, so NPCs look at the new hour on the next step (home at night, out by day) instead of finishing a block that no longer fits. Crafts are left alone.

`Config/DefaultGame.ini` sets `SkyDayRealSeconds=0.0` under `[/Script/DASimulation.DAWorldEnvironmentSettings]`, which makes the sun and moon follow this same world time. See [World Time and Weather](World-Time-and-Weather).

### Needs

Every NPC has three needs on a 0..1 scale (`FDANeedValues`: `Hunger`, `Rest`, `Safety`; 1 = fully satisfied). Each archetype has an `FDANeedRule` per need. The defaults are set in the `UDANpcArchetype` constructor (`DANpcArchetype.cpp`):

| Need | `DecayPerSimHour` | `StartValue` | `ActBelow` | What happens below `ActBelow` |
|---|---|---|---|---|
| Hunger | 1/24 (0.0417) | 1.0 | 0.4 | Eats one item that restores hunger, best first |
| Rest | 1/16 (0.0625) | 1.0 | 0.25 | Goes home to rest (if idle) |
| Safety | 0 | 1.0 | 0.3 | Goes home to rest (if idle) |

Other need tuning on the archetype:

| Property | Default | Meaning |
|---|---|---|
| `RestRecoveryPerSimHour` | 1/8 (0.125) | Rest regained per sim hour while resting |
| `SafetyRecoveryPerSimHour` | 0.25 | Safety regained per sim hour while resting |
| `RestUntil` | 0.95 | Resting ends once Rest and Safety are both at or above this |
| `StarvationDeathSimHours` | 0 (off) | Sim hours at zero Hunger before the NPC dies; 0 means it never starves to death |

Worked numbers with the defaults:

- From full, Hunger reaches 0.4 after (1 - 0.4) / (1/24) = 14.4 sim hours, which is 3.6 real hours.
- From full, Rest reaches 0.25 after 0.75 / (1/16) = 12 sim hours.
- Needs keep decaying while resting, so Rest climbs at 1/8 - 1/16 = 1/16 per sim hour net. Going from 0.25 to 0.95 takes 0.7 / (1/16) = 11.2 sim hours (2.8 real hours).
- Safety has no threat model yet. It decays at 0 by default and only recovers by resting.

### Eating

`FDANpcSimulation::TryEat` runs every step for every living NPC. For each need below its `ActBelow`, the NPC eats at most one item that the archetype lists for that need in `Consumables`, in list order, taking the first one it actually holds. Eating is instant and happens on top of whatever action is under way. The item is removed through `FDAInventory::RemoveItem`, so it really leaves the NPC's pack.

The code presets (`DANpcArchetypePresets.cpp`) give every archetype the same menu, in this order of preference:

| Order | Item | Hunger restored | Note |
|---|---|---|---|
| 1 | `Item_CookedMeat` (Roast Meat) | 0.60 | |
| 2 | `Item_Bread` (Loaf of Bread) | 0.55 | Baked by cooks from grain |
| 3 | `Item_Egg` | 0.30 | From hen runs |
| 4 | `Item_GoatMilk` | 0.30 | From goat pens |
| 5 | `Item_Cabbage` | 0.35 | From fields |
| 6 | `Item_Turnip` | 0.30 | From fields |
| 7 | `Item_SaltedMeat` (Salt Meat) | 0.50 | Listed after farm food so salt stores are kept |
| 8 | `Item_Grain` | 0.15 | Raw grain only beats raw meat |
| 9 | `Item_RawMeat` | 0.25 | Last: only when desperate |

### Starvation

After eating, if Hunger is still exactly 0, the NPC's `StarvingSeconds` grows by the step length; any Hunger above 0 resets it. When `StarvationDeathSimHours` is above 0 and `StarvingSeconds` passes it, the NPC dies with cause `Starvation`. The default is 0 on every archetype and preset, so a missing food chain cannot empty a town. Turn it on per archetype once the economy can feed them. The one-year world test reports "starving" separately: Hunger at zero for 48 sim hours (see [One-Year World Test](One-Year-World-Test)). The town ledger uses 24 sim hours (see [Living Towns](Living-Towns)).

### Work and crafting

An idle NPC chooses in this order (`FDANpcSimulation::ChooseAction`):

1. **Rest** if Rest is below its `ActBelow` or Safety is below its `ActBelow`.
2. **Craft** the first recipe in `WorkRecipes` it has the inputs for (`FDAInventory::CanCraft`). Crafting always comes first, at any hour.
3. **Shift work** if the world-clock hour is inside its shift (`IsShiftHour`): `Working` with no recipe for a block of `ShiftBlockSimHours`, cut short so it ends no later than `ShiftEndHour`. This makes nothing; it sends the body to its work spot.
4. Otherwise stay **idle**.

Craft duration in sim time is `CraftSeconds x TimeRatio x WorkTimeMultiplier` (`CraftDurationSimSeconds`). `CraftSeconds` on a recipe is real time, as for players, so at `WorkTimeMultiplier` 1 an NPC crafts at the same real-world pace as a player. Inputs are taken only when the timer ends, through `FDAInventory::Craft`, which checks again and is all or nothing. If the inputs are gone or the outputs no longer fit, nothing changes and a `CraftFailed` event is raised.

Example: `Recipe_BakeBread` (3 `Item_Grain` to 2 `Item_Bread`, `CraftSeconds` 5 in `DAItemPresets.cpp`) takes 5 x 4 = 20 sim seconds, so it completes inside one 60-second step.

| Shift property | Default | Meaning |
|---|---|---|
| `bWorksShifts` | true | Works its trade during shift hours when it has nothing to craft |
| `ShiftStartHour` | 7 | World-clock hour the shift starts. A start after the end wraps past midnight (a night watch) |
| `ShiftEndHour` | 18 | World-clock hour the shift ends |
| `ShiftBlockSimHours` | 2 | Length of one block before the NPC looks at its needs and recipes again (30 real minutes) |
| `WorkTimeMultiplier` | 1.0 | Multiplies recipe craft time |

`IsShiftHour` returns false when `bWorksShifts` is off or start equals end.

### Archetype presets

`DANpcArchetypePresets` defines working archetypes in code so settlements can be founded before any data asset exists. There is one per faction and role: 10 factions x 7 roles = 70 IDs of the form `Archetype_<Faction>_<Role>` (for example `Archetype_EmberCrown_Smith`). A real `DANpcArchetype` asset with the same name replaces its preset.

Factions (ID suffix, then the display name from the naming data): `EmberCrown` (Hearthcrown), `Wyrdkin` (Barrow), `GreyCloister` (Ashen Bell), `SteppeHosts` (Saltgrass), `FreeCompanies` (Coinsworn), `Netwardens`, `IronholdClans`, `Rootwise`, `LastWard`, `Wellkeepers`.

Settings shared by every preset (`Build` in `DANpcArchetypePresets.cpp`):

| Property | Value |
|---|---|
| `FactionId` | `Faction_<Faction>` |
| `InventorySlots` | 16 (the class default is 12) |
| `StartingItems` | 3 x `Item_SaltedMeat`, plus the role's materials |
| `TradePolicy.bTrades` | true |
| `TradePolicy.StartingCoins` | 300 unless the role changes it |
| `TradePolicy.CoinReserve` | 20 |
| `TradePolicy.Goods` | `Item_CookedMeat` (keep 2, buy up to 4, base 6), `Item_SaltedMeat` (keep 2, buy up to 4, base 8) |
| `TradePolicy.bTradeForNeeds` | true |
| `TradePolicy.MaxFoodListed` | 3 |
| `TradePolicy.PriceHints` | grain 1, turnip 1, cabbage 2, egg 1, goat milk 2, bread 3 |

Per role:

| Role | `RoleTitle` | Starting items (extra) | Work recipes | Starting coin | Shift | Shop |
|---|---|---|---|---|---|---|
| Carpenter | carpenter | 6 logs, 3 bones | `Recipe_SawPlanks`, `Recipe_FletchArrows` | 300 | 07-18 | yes |
| Smith | smith | 8 iron ore | `Recipe_SmeltIron`, `Recipe_Pickaxe`, `Recipe_Dagger`, `Recipe_Axe`, `Recipe_Spear`, `Recipe_Sword` | 600 | 07-18 | yes, `MarkupPercent` 140 |
| Tanner | tanner | 6 hides | `Recipe_TanHide`, `Recipe_LeatherJerkin` | 300 | 07-18 | yes |
| Cook | cook | 6 raw meat, 2 salt | `Recipe_CookMeat`, `Recipe_SaltMeat`, `Recipe_BakeBread` | 300 | 07-18 | yes, open 05:00 to 23:00 |
| Farmer | farmer | 6 grain | none | 80 | none (`bWorksShifts` false) | no |
| Soldier | soldier | 1 spear | none | 150 | 06-20 | no |
| Labourer | labourer | none | none | 60 | none (`bWorksShifts` false) | no |

Farmers and labourers have no shift blocks because their work is farm jobs, which the farm step only gives to NPCs that are not busy (see [Farms and Food](Farms-and-Food)). Each crafter's trade goods list adds its inputs and outputs with fixed stock levels and base prices (for example the smith keeps 4 and buys up to 12 iron ore at base 6, and sells swords at base 110).

Raw materials (logs, ore, hides, raw meat, salt) come from players and farms: NPCs cannot fell, mine or hunt. When a crafter runs out, its shortage becomes a work order on the job board (see [Livelihoods and Jobs](Livelihoods-and-Jobs)).

### Archetype data (`UDANpcArchetype`)

`UDANpcArchetype` is a primary data asset (asset type `DANpcArchetype`, registered in `Config/DefaultGame.ini` and scanned under `/Game/DarkAge`). The asset name is the archetype ID. Records point at an archetype by ID, so a balance change applies to every NPC of that kind on the next step, saved NPCs included.

| Group | Properties |
|---|---|
| Display and identity | `DisplayName`, `FactionId` (matches a naming profile's `Faction`), `RoleTitle` (lower case, as it reads in a title: "tanner", "gate warden") |
| Needs | `Hunger`, `Rest`, `Safety` (`FDANeedRule`), `RestRecoveryPerSimHour`, `SafetyRecoveryPerSimHour`, `RestUntil`, `StarvationDeathSimHours` |
| Food ("menu") | `Consumables`: `FDANpcConsumable` entries of item, need and `Restore` (default 0.5), in order of preference |
| Work | `WorkRecipes` (shared `DARecipe` IDs, in order of preference), `WorkTimeMultiplier`, `bWorksShifts`, `ShiftStartHour`, `ShiftEndHour`, `ShiftBlockSimHours` |
| Inventory | `InventorySlots` (12), `MaxWeight` (0 = no limit), `StartingItems` |
| Market trading | `TradePolicy` (`FDANpcTradePolicy`, see below) |
| Shop policy | `Shop` (`FDANpcShopPolicy`, see below) |
| Visuals | `Mesh`, `AnimClass` (win over the looks data), `DefaultAttributesEffect` (gameplay effect applied to the body's ability system on spawn) |

In the editor, `IsDataValid` refuses consumables that are not `DAItem`s, work recipes that are not `DARecipe`s, starting items with a count below 1 or no item, price hints with no item or a base price below 1, and `HistoryMinPercent` above `HistoryMaxPercent`.

#### Trade policy (`FDANpcTradePolicy`)

| Property | Class default | Meaning |
|---|---|---|
| `bTrades` | false | Takes part in the regional market |
| `StartingCoins` | 0 | Coin a new NPC starts with (a one-time faucet) |
| `CoinReserve` | 0 | Coin never spent on buying, so listing fees can be paid |
| `TradeIntervalSimHours` | 1.0 | Sim hours between market visits (15 real minutes) |
| `MaxUnitsPerOrder` | 20 | Most units in one order |
| `Goods` | empty | Fixed rules per item (`FDANpcTradeGood`: `KeepStock`, `BuyUpTo`, `BasePrice` 10, `MinSellPercent` 60, `MaxBuyPercent` 150) |
| `bTradeForNeeds` | false | Also buy food and recipe inputs, and sell everything else above what it keeps |
| `FoodStockSimHours` | 24 | Food to keep on hand, in sim hours of the need it restores |
| `CraftsToStock` | 2 | Inputs to keep for this many crafts of each work recipe |
| `KeepOtherItems` | 0 | Units of every other item held back from sale |
| `DefaultBasePrice` | 10 | Worth of an item that no hint names and no trade has priced |
| `PriceHints` | empty | Base prices by item |
| `HistoryMinPercent` / `HistoryMaxPercent` | 50 / 200 | Band around the base price inside which recent trades are believed |
| `CraftProfitPercent` | 120 | Lowest sell price for a crafted good, as a share of what its inputs cost now |
| `HungryBuyPercent` | 250 | Highest food price, as a share of its price, when hungry with nothing to eat |
| `MaxFoodListed` | 0 (presets 3) | Most units of one food it eats that it keeps listed; the rest stays in its pack for neighbours |
| `MaxCoinsPerVisit` | 0 | Most coin one visit may put into buy orders (0 = only the reserve limits it) |

#### Shop policy (`FDANpcShopPolicy`)

Data only; the rules are `FDAShopLogic` in `DALivelihoods` (see [NPC Shops and Haggling](NPC-Shops-and-Haggling)).

| Property | Default | Meaning |
|---|---|---|
| `bKeepsShop` | false (true for preset carpenters, smiths, tanners, cooks) | Players can trade face to face |
| `MarkupPercent` | 125 | Asking price share of the reference price when stock is plentiful |
| `ScarcityPercent` | 175 | Asking price climbs to this share of the marked-up price on the last unit |
| `PlentifulUnits` | 10 | Units for sale at which the price stops dropping |
| `bBuysFromPlayers` | true | Buys what it wants for itself or its work |
| `BuyPercent` | 70 | Pay share of the reference price when it has none |
| `GlutPercent` | 50 | Falls to this share of that on the last unit it still wants |
| `OpenHour` / `CloseHour` | 6 / 21 | World hours the shop is open (equal = always open; close below open = past midnight) |
| `FriendDiscountPercent` | 10 | Off for a customer it remembers helping it or its family |

### Market trading limits

NPC market visits (`FDANpcTrader`) run only when `bNpcTradingEnabled` is on in Project Settings and the archetype has `TradePolicy.bTrades`. All NPCs of one region together are capped per sim day by `FDANpcMarketLimits::Defaults()`:

| Limit | Default |
|---|---|
| `MaxCoinsPerRegionPerDay` | 20000 |
| `MaxUnitsListedPerItemPerDay` | 200 |
| `MaxUnitsBidPerItemPerDay` | 200 |

The region remembers a smoothed price of recent trades per item (`FDANpcRegionTradeState`: each new last-trade price moves it a quarter of the way). When trading for needs, an NPC buys the cheapest meal on offer (best ask per unit of hunger restored), not always the first food on its list. Day counters and price memory are not saved. The full trading rules belong to [Regional Markets and Coin](Regional-Markets-and-Coin).

### Food sharing

`FDANpcSharing::ShareFood` runs once per server frame after the steps when `bNpcFoodSharing` is on (default on). For every living NPC, in ID order:

1. It is a taker if Hunger is below its archetype's Hunger `ActBelow` (0.4) **and** it holds no food at all (its "cover", the sum of count x restore over its menu, is 0).
2. It looks at living neighbours with the same `HomeRegion`, in ID order.
3. A neighbour can give only food beyond its own stock: `cover - DecayPerSimHour x FoodStockSimHours`. With preset numbers that stock is 1/24 x 24 = 1.0 unit of hunger.
4. The taker takes the first food on its own menu that the giver holds, provided the giver's spare cover is at least what one unit is worth to the giver.
5. One unit moves from one pack to the other through `FDAInventory` (removed, then added; if the taker's pack is full it goes back). No coin moves, nothing is created or destroyed.

Each taker gets at most one unit per pass. `FDANpcShareStats` counts units shared and hungry NPCs left unfed. The rule has no randomness.

## How it works

### Pieces

| Type | File | What it is |
|---|---|---|
| `FDANpcId` | [`DANpcTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcTypes.h) | Stable NPC ID (int64, never reused, 0 = none) |
| `FDANpcRecord` | same | One NPC as plain data |
| `FDANpcSpawnParams` | same | What to create an NPC with; anything empty comes from the archetype |
| `FDANpcEvent` / `EDANpcEventType` | same | Ate, StartedResting, FinishedResting, StartedWork, Crafted, CraftFailed, Died, FinishedShift |
| `UDANpcArchetype` | [`DANpcArchetype.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcArchetype.h) | Rules for a kind of NPC (primary data asset) |
| `FDANpcArchetypeSource` | same | Read-only lookup from IDs to archetypes, so the core works in game and in tests |
| `DANpcArchetypePresets` | [`DANpcArchetypePresets.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcArchetypePresets.h) | The 70 code archetypes |
| `FDASimClock` | [`DASimClock.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DASimClock.h) | Real time to fixed steps |
| `FDANpcSimContext` | [`DANpcSimulation.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcSimulation.h) | What a step reads but does not own: item catalog, archetypes, time ratio, world seed, naming overrides, calendar offset |
| `FDANpcSimulation` | same | All records and the rules; plain C++, deterministic |
| `UDANpcSimulationSubsystem` | [`DANpcSimulationSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcSimulationSubsystem.h) | Tickable world subsystem that owns the simulation on the server |
| `FDANpcNaming`, `FDANamingProfile` | [`DANpcNaming.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcNaming.h) | Names and titles |
| `FDANpcSharing` | [`DANpcSharing.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcSharing.h) | Neighbours feeding the hungry |
| `FDANpcTrader`, `IDANpcMarketPort` | [`DANpcTrader.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcTrader.h) | NPC market visits |
| `FDANpcMarketLimits`, `FDANpcRegionTradeState` | [`DANpcMarketEconomy.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcMarketEconomy.h) | Regional caps and price memory |
| `FDANpcSocialSystem`, `FDANpcMemoryBank` | `DANpcSocial.h`, `DANpcMemory.h` | Memories, rumour, families (see [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family)) |
| `FDAPlayerPersonRegistry` | [`DAPlayerPersons.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DAPlayerPersons.h) | One lasting number per player for NPC memory |
| `DANpcPersistence` | [`DANpcPersistence.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcPersistence.h) | The `DANpcSim` save section |
| `FDASimRandom` | `DASimRandom.h` | SplitMix64 generator seeded per decision |
| `UDASimulationSettings` | [`DASimulationSettings.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DASimulationSettings.h) | Project Settings > Game > DarkAge Simulation |
| `ADASettlement`, `FDASettlementPlanner` | [`DALivelihoods/.../DASettlement.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Settlements/DASettlement.h) | Founds a region's NPCs and plans their homes and farm |

### Why a separate module

`DASimulation` depends on `DAGameplay` for `FDAInventory`, `FDAItemCatalog` and the item and recipe definitions. Player gameplay must not depend on the simulation, and the module boundary makes that a build error. The core runs without actors or ability systems, and changes to GAS, combat or the player inventory do not rebuild it. See [Architecture and Modules](Architecture-and-Modules).

### The record

`FDANpcRecord` holds everything about one NPC:

| Field | Meaning |
|---|---|
| `Id` | `FDANpcId`, assigned once by `AddNpc` |
| `ArchetypeId` | Primary asset name of its `UDANpcArchetype` |
| `DisplayName`, `GivenName`, `FamilyName` | Name (see Naming) |
| `Sex` | `EDANpcSex` Female or Male |
| `FactionId` | Copied from the archetype at birth |
| `Standing` | `EDANpcStanding` Common, Journeyman or Master; shown in titles, nothing earns it yet |
| `HomeRegion`, `HomeLocation` | Where it lives |
| `Needs` | `FDANeedValues` |
| `Coins` | Its own purse; only market trades, shops, quests and wages move it |
| `NextTradeSimTime` | Sim time of its next market visit |
| `Inventory` | `FDAInventory`, the same struct and rules as player inventories |
| `Action`, `CurrentRecipeId`, `ActionRemainingSeconds` | `EDANpcAction` Idle, Resting or Working, and the timer |
| `StarvingSeconds` | Sim seconds Hunger has sat at 0 |
| `bAlive`, `DeathCause`, `DeathSimTime` | Life; `bAlive` never goes back to true |
| `Family` | `FDANpcFamily` links by ID |
| `Memories` | `TArray<FDANpcMemory>`, at most `Capacity` |
| `bHasProxyActor` | Reserved for the body system; not used yet |

### One step

`UDANpcSimulationSubsystem::Tick` advances the clock and runs every released step. Per step:

```mermaid
flowchart TD
    A[Clock.Advance real seconds] --> B{steps to run}
    B -->|for each step| C[FDANpcSimulation::Step]
    C --> D[Social.HandleEvents: deaths become memories]
    D --> E[Social.Advance: gossip clock]
    E --> B
    B -->|after the steps| F[FDANpcSharing::ShareFood if bNpcFoodSharing]
    F --> G[RunMarketVisits if bNpcTradingEnabled]
    G --> H[Broadcast OnNpcEvent for every pending event]
```

Inside `FDANpcSimulation::Step`, NPCs are processed in ID order. Dead NPCs are skipped, and an NPC whose archetype is not loaded is frozen rather than guessed at. For each living NPC (`StepNpc`):

1. `DecayNeeds`: each need drops by `DecayPerSimHour x hours`.
2. `ProgressAction`: resting recovers Rest and Safety and ends at `RestUntil`; working counts down and, at the end, either finishes a shift block (`FinishedShift`) or crafts through `FDAInventory::Craft` (`Crafted` or `CraftFailed`).
3. `TryEat`.
4. Starvation check.
5. `ChooseAction` if idle.

Determinism: IDs only grow, records are never removed, every step is the same length and the core has no randomness, so the same records, data and steps always give the same world (`DA.Simulation.Determinism.SameInputsSameWorld`).

### Death

`KillNpc` and starvation are the only ways to die. `KillNpc` refuses unknown or already dead NPCs. `Die` sets `bAlive` false, records the cause and time, clears the action and raises a `Died` event with the killer (`Instigator`; an NPC is never recorded as its own killer) and the place (its home unless the caller gave one). The dead never decay, eat, work, raise events or get bodies, and `GetMutableInventory`, `GetMutableLivingNpc` and `GetMutableMemories` return null for them. Looting the dead is planned as its own explicit API.

`KillNpcBy(Id, Killer, Location, Cause)` on the subsystem records who did it, so neighbours remember the killer. On master it is called by `ADASimulationNpc` when a body's health runs out (with `GetPlayerPerson` of the killer) and by `UDABattleSubsystem` for soldiers who fall in battle.

### Naming

Names are generated inside `AddNpc` by `FDANpcNaming::AssignIdentity`, deterministically from the world seed (`WorldSeed`, default 20261217), the NPC's ID and its faction's profile:

1. All rolls are drawn up front in a fixed order from `FDASimRandom::Seed(WorldSeed, NpcId, 'NAME')`: a sex roll (50/50), a given-name roll, a family-name roll and a parent roll.
2. If `FDANpcSpawnParams::DisplayName` is set, it is used as written and split at the last space into given and family name. Otherwise the given name comes from the profile's `FemaleNames` or `MaleNames`.
3. The family name is inherited from a named parent by the profile's `SurnameRule` (`FromFather`, `FromMother` or `Either`, the last picked by the parent roll), else from a named sibling, else a fresh one from `FamilyNames`.

Profiles come from `Content/DarkAge/Data/Naming.json` (all ten factions; generated from the world pack by `scripts/data/import_world_pack.py`). Project Settings > DarkAge Simulation > Naming > `NamingProfiles` replaces any faction's profile. If the file is missing, five built-in profiles cover the original factions, and an NPC with no faction uses a generic profile (the Coinsworn lists with no faction word).

What `Naming.json` holds on master:

| Faction | Title word | Surname rule | Female / male / family names |
|---|---|---|---|
| `Faction_EmberCrown` | Hearthcrown | FromFather | 750 / 750 / 456 |
| `Faction_Wyrdkin` | Barrow | FromFather | 750 / 750 / 460 |
| `Faction_GreyCloister` | Ashen Bell | Either | 750 / 750 / 459 |
| `Faction_SteppeHosts` | Saltgrass | FromFather | 750 / 750 / 460 |
| `Faction_FreeCompanies` | Coinsworn | Either | 750 / 750 / 459 |
| `Faction_Netwardens` | Netwarden | FromFather | 150 / 150 / 458 |
| `Faction_IronholdClans` | Ironhold | FromMother | 150 / 150 / 460 |
| `Faction_Rootwise` | Rootwise | Either | 150 / 150 / 459 |
| `Faction_LastWard` | Last Ward | FromFather | 150 / 150 / 460 |
| `Faction_Wellkeepers` | Wellkeeper | FromFather | 150 / 150 / 460 |

`GetNpcTitle(Id)` returns `FDANpcNaming::MakeTitle`: the full name, a comma, then the profile's `FactionAdjective`, the standing word (`JourneymanWord` "journeyman" or `MasterWord` "master") and the archetype's `RoleTitle`, skipping empty parts. Example from the code comments: "Edda Wainwright, Barrow tanner". It is built on the server and replicated on the body as `Title` for nameplates; a client's own text is never trusted.

### Founding settlements

`ADASettlement` (in `DALivelihoods`) is placed once per region. On the server at begin play it:

1. Registers its region, faction and land with the town ledger (`UDATownSubsystem::RegisterTown`).
2. Tells the body system where its work area, market and wander area are (`UDASimulationNpcProxySubsystem::SetRegionPlaces`).
3. If `bPlanFarm` is on, registers its own village fields and hen runs with `UDAFarmSubsystem` (see [Farms and Food](Farms-and-Food)).
4. After `SeedDelaySeconds` (2 real seconds, so a saved world has restored its NPCs first) calls `SeedIfEmpty`.

`SeedIfEmpty` adds NPCs only if nobody lives in the region and nobody ever has: the ledger's `IsFounded` and any record (living or dead) with that `HomeRegion` both count as "settled before". An emptied town stays empty unless Project Settings > DarkAge Towns > `bRefillEmptyTowns` is on or `da refound` calls it with `bEvenIfFounded`. It never adds people to a living town.

For each `FDASettlementRole` it adds `Count` NPCs of archetype `DANpcArchetypePresets::MakeId(FactionId, Role)`. Homes come from `FDASettlementPlanner::PlanHomes(Centre, Radius, Count, HomeSeed(Region, Faction))`: SplitMix64-scattered points that cluster towards the middle (distance = Radius x (0.15 + 0.85 x sqrt(u))). The same region and faction always give the same homes, which is how the farm planner puts hen runs beside the right houses. Finally it calls `MarkFounded` on the ledger.

`ADASettlement` defaults:

| Property | Default |
|---|---|
| `Region` | `Region_Default` |
| `FactionId` | `Faction_EmberCrown` |
| `Radius` | 3000 cm |
| `Roles` | Carpenter 1, Smith 1, Tanner 1, Cook 1, Labourer 3, Farmer 2, Soldier 6 (15 people) |
| `WorkArea` / `WorkAreaRadius` | (600, 0, 0) relative / 1200 cm |
| `MarketArea` / `MarketAreaRadius` | (0, 0, 0) relative / 700 cm |
| `WanderRadiusFraction` | 0.7 of `Radius` |
| `FoundingBuildings` | 0 (= one per founder) |
| `bPlanFarm` / `FieldsPerResident` / `HomesPerHenRun` | true / 2 / 2 |
| `SeedDelaySeconds` | 2 s |

In `Lvl_SunderedReach` the settlements are placed by `scripts/editor/place_settlements.py`, which sets `Region` to `Region_<site id>`, the faction from the site plan, the radius by kind, the land survey, and the founding roles from its `PEOPLE` table:

| Site kind | Founders | Radius |
|---|---|---|
| hamlet | Labourer 2, Farmer 1, Cook 1, Carpenter 1 (5) | 2000 cm |
| village | Labourer 3, Farmer 2, Cook 1, Carpenter 1, Tanner 1, Smith 1, Soldier 1 (10) | 3000 cm |
| town | Labourer 4, Farmer 2, Cook 2, Carpenter 1, Tanner 1, Smith 2, Soldier 3 (15) | 4500 cm |
| hold | Labourer 2, Farmer 2, Cook 1, Smith 1, Soldier 8 (14) | 3500 cm |
| city | Labourer 6, Farmer 3, Cook 3, Carpenter 2, Tanner 2, Smith 2, Soldier 6 (24) | 6000 cm |

Unknown kinds get the village list. The one-year world test mirrors this table in `DAWorldYear::GetFoundingRoles`; the two must be changed together. Re-run the script in the editor after changing it so placed settlements get the new roles. The admin command `da npc` can also add NPCs by faction and role with their home where you look.

### Reading inventories without spawning actors

Every system that needs an NPC's goods reads or writes the record, not an actor:

- `FDANpcSimulation::GetMutableInventory` and `GetMutableLivingNpc` give server code a living NPC's `FDAInventory` or whole record; both return null for unknown or dead NPCs.
- The market visit, the farm step (harvests in, feed out), food sharing, shops, quest escrow, hire wages and the town census all go through these. None of them needs a body near a player.
- All item moves use the shared `FDAInventory` rules (all-or-nothing add, remove and craft), exactly as for players.
- Archetypes are referenced by ID only, so the rules always come from the current assets.

### Bodies

`UDASimulationNpcProxySubsystem` spawns an `ADASimulationNpc` for living NPCs whose home is within `RelevanceRadius` (5000 cm) of a player, up to `MaxProxies` (50), checking every `RelevanceCheckInterval` (2 s), and removes the body once every player is past `DespawnRadius` (6000 cm). Details are on [NPC Bodies and Animation](NPC-Bodies-and-Animation).

## Server authority and replication

- `UDANpcSimulationSubsystem::ShouldCreateSubsystem` creates it in every game world, but `OnWorldBeginPlay` returns early when the net mode is `NM_Client`, so on a client it never ticks and every call returns empty, false or an invalid ID.
- No RPC reaches the simulation. Items enter or leave an NPC's inventory only through server code calling the shared `FDAInventory` rules.
- `GetMutableLivingNpc` and `GetMutableNpcInventory` are C++ only and return null on a client.
- Bodies replicate a small view (ID, region, title, look faction, trade, sex, errand, at-spot flag, shop flag, dead flag). The record itself is never sent.
- `GetPlayerPerson(PlayerState)` gives every player one lasting person number tied to their online-ID key (the same key saving and the market use). Every fact, memory or belief about a player must use it, never `APlayerState::GetPlayerId`, which changes each session.
- Market trades go through `UDAMarketSubsystem` (`FWorldMarketPort`), so each NPC fill fires the same events players' market components listen to.

## Data assets, settings and content

### Project Settings > Game > DarkAge Simulation (`UDASimulationSettings`)

Saved to `Config/DefaultGame.ini` under `[/Script/DASimulation.DASimulationSettings]`.

| Category | Setting | Default | Meaning |
|---|---|---|---|
| Time | `TimeRatio` | 4.0 | Sim seconds per real second |
| Time | `StepSimSeconds` | 60.0 | Fixed step length |
| Time | `MaxStepsPerFrame` | 8 | Step cap per frame |
| Simulation | `bSimulationEnabled` | true | Turns the simulation off without removing anything |
| Simulation | `bNpcTradingEnabled` | false | NPC market visits |
| Simulation | `bNpcFoodSharing` | true | Neighbours feed the hungry |
| Simulation | `NpcMarketLimits` | 20000 coin, 200 listed, 200 bid per region per sim day | Regional NPC caps |
| Simulation | `WorldSeed` | 20261217 | Seeds generated names |
| Naming | `NamingProfiles` | empty | Replaces a faction's names |
| NPC Bodies | `bNpcBodiesEnabled`, `DefaultBodyLooks`, `LookRules`, `GroundTraceUp` (300), `GroundTraceDown` (5000), `HomelessWanderRadius` (1000) | | See [NPC Bodies and Animation](NPC-Bodies-and-Animation) |
| NPC Bodies > Performance | `BodyPerformance` | | Draw, animation, tick and network cost |
| NPC Bodies > Glance / Greetings | `Glance`, `Greetings` | | Look-at and greetings |
| Memory and Rumour | `Social` | | See [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family) |

`bNpcTradingEnabled` is off in Project Settings. Its tooltip says to leave it off on a persistent server until NPC records are saved; they are now saved (section `DANpcSim`), and the one-year world test runs with trading on.

### Content

- NPC archetype assets: class `DANpcArchetype`, under `Content/DarkAge/NPCs/Archetypes/` by convention (anywhere under `/Game/DarkAge` is scanned). The asset name is the ID; do not rename shipped archetypes.
- `Content/DarkAge/Data/Naming.json`: naming profiles.
- `Content/DarkAge/Data/NpcLooks.json`: body looks, gaits and work activities.
- `Data/World/sundered_reach_sites.json`: the site plan `place_settlements.py` reads.

At begin play the subsystem loads every `DANpcArchetype` asset synchronously through the Asset Manager (archetypes are small and the first step needs them), then adds a preset for every preset ID no asset claimed. If the Asset Manager is not initialized it logs an error and uses presets only.

## Saving

| Section | Kind | Version | Holds |
|---|---|---|---|
| `DANpcSim` | world | 2 | Sim time, `NextNpcId`, every NPC record (alive or dead) with needs, inventory, coin, action, family and memories, plus the social clocks `NextFactId`, `PendingGossipSeconds`, `GossipTicks`, `LastSpeakerId` |
| `DAPlayerPersons` | world | 1 | Player key to person number, and the next number |
| `DAWorldClock` | world | 1 | `WorldSeconds` and `SkyDayFraction` |

All are registered with `UDAPersistenceSubsystem` and saved in the same world checkpoint as the markets that hold NPC orders. `DANpcPersistence::Write` is deterministic. `Read` checks every value before anything is applied (caps: `MaxNpcs` 2,000,000, `MaxMemoriesPerNpc` 4096, `MaxRelativesPerList` 4096) and `ValidateRelations` checks that family links agree both ways and point at real NPCs. `FDANpcSimulation::RestoreState` refuses to load into a simulation that already has NPCs and checks that IDs are strictly increasing and below `NextNpcId`; on failure nothing changes.

Version 1 of `DANpcSim` has the same bytes but was written before archetypes gave NPCs their `StartingItems` at spawn. Loading one sets `bFromBeforeStarterItems`, and `FDANpcSimulation::TopUpStartingItems` gives every living NPC whatever of its starting items it lacks, once; the next save is version 2.

Players with only a per-session key still get a person number, but their entry is not saved. When a save arrives after some players were already numbered, those players keep fresh numbers after the saved range.

Not saved: the per-region market day counters and price memory, and greeting cooldowns.

## Console and admin commands

Cheat console commands (`ECVF_Cheat`, compiled out of shipping builds):

| Command | What it does |
|---|---|
| `DA.Sim.Dump` | Logs every NPC: needs, action, recipe and inventory |
| `DA.Sim.AddNpc <ArchetypeAssetName> [Count]` | Adds 1 to 1000 NPCs (named `<Archetype> <n>`) |
| `DA.Sim.Kill <NpcId> [KillerPlayerId]` | Kills an NPC for good, optionally by a player person number, seen by neighbours |
| `DA.Sim.Memories <NpcId>` | Logs family and memories |
| `DA.Sim.Beliefs <Region> <PlayerId>` | What a region believes about a player |
| `DA.Sim.Gossip` | Runs one gossip tick now and logs its stats |

They find the running server simulation in the command's world, or any running one (PIE clients type into their own world).

Admin suite commands that touch the simulation (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)): `da sim` (status: running, living and total NPCs, simulated time, speed), `da npc` (add NPCs by faction and role or archetype), `da npcset <target | id> <food | rest | safety | coin> <value>`, `da timescale`, `da time`, `da skip`, `da inspect`, and the `sim` overlay.

## Tests

Filter `DA.` (with the dot). Simulation tests live in `Source/DASimulation/Private/Tests/` and need no world: items, recipes and archetypes are transient objects (`DANpcSimTestData.h`).

| Prefix | Covers |
|---|---|
| `DA.Simulation.Clock.*` | `FourToOneRatio`, `CapsStepsAfterHitch` |
| `DA.Simulation.Needs.*` | `DecayAtArchetypeRates`, `EatsSharedItemsFromInventory`, `RestsAtHomeUntilRecovered` |
| `DA.Simulation.Work.*` | `CraftsFromSharedRecipes`, `CraftRechecksInputsAtTheEnd`, `ShiftWorkWithNothingToCraft`, `ShiftFollowsTheWorldClock` |
| `DA.Simulation.Death.*` | `DeadNpcsNeverAct`, `StarvationIsPermanent` |
| `DA.Simulation.Determinism.SameInputsSameWorld` | 20 NPCs over 3000 steps, twice, identical |
| `DA.Simulation.Spawn.ArchetypeSetsTheStart` | Unknown archetype refused; slots, items, home, family links |
| `DA.Simulation.Naming.*` | Profiles, inheritance, seeded rules, titles, enough names per faction |
| `DA.Simulation.WorldContent.*` | `Naming.json` parses, merges and names every faction |
| `DA.Simulation.Persistence.*` | `RoundTripThenSameFuture`, `RefusesBadData`, `OldSavesGetStartingItems` |
| `DA.Simulation.PlayerPersons.SameNumberAfterRestart` | Person numbers survive a restart |
| `DA.Simulation.Trade.*` | NPC market visits, need goods, price band, regional caps, conservation over three days |
| `DA.Simulation.WorldYear.*` | The whole world for a year (see [One-Year World Test](One-Year-World-Test)) |

Memory, rumour, family, body, glance and greeting tests are listed on their own pages. Run from the editor (Window > Test Automation) or the command line with `-ExecCmds="Automation RunTests DA.Simulation;Quit"`. See [Build and Test Guide](Build-and-Test-Guide).

## Known gaps and open work

- **Safety has no threat model.** It decays at 0 and recovers only by resting.
- **Starvation death is off** on every archetype (`StarvationDeathSimHours` 0).
- **NPCs gather only at village workings.** Settlements with five or more field hands have an iron seam and a woodlot, where labourers dig ore and cut logs with tools that wear out, so smiths make tools all year. NPCs still don't hunt, and players remain the main supply of ore and the only one of rarer goods.
- **No births, ageing or inheritance of inventories.** `EDANpcDeathCause::OldAge` is reserved. Family links exist, but no new NPCs are born.
- Killings, assaults and thefts now reach NPC memory through the justice system, each remembered and gossiped as its own kind of crime ([Justice, Jail and Prison](Justice-Jail-and-Prison)). Help and fair trade are not reported yet.
- **Looting the dead** has no API yet.
- **Consumable data lives on the archetype**, not the item: "what this item restores" is planned to move onto the item definition so players and NPCs eat by the same data.
- **Some help text lags the roles.** The `da npc` help, the `FDANpcLookRule::Role` tooltip and the `FDASettlementRole::Role` tooltip list six roles; Farmer exists as a seventh preset role.
- **Scale** has not been profiled in the real server build at thousands of NPCs.

## Related pages

- [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family)
- [Farms and Food](Farms-and-Food)
- [Living Towns](Living-Towns)
- [Livelihoods and Jobs](Livelihoods-and-Jobs)
- [NPC Bodies and Animation](NPC-Bodies-and-Animation)
- [One-Year World Test](One-Year-World-Test)
- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling)
- [World Time and Weather](World-Time-and-Weather)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Architecture and Modules](Architecture-and-Modules)
- Source: [`Source/DASimulation`](https://github.com/Raio-Core/DA/tree/master/Source/DASimulation), design notes [`Docs/TDD/07-NPC-Simulation.md`](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/07-NPC-Simulation.md)
