# Livelihoods and Jobs

`DALivelihoods` is the module where players and simulated NPCs earn, spend and fight for a living. It holds the work that ties the two together: the job board where NPCs post supply orders, hirelings paid from a player's wallet into an NPC's purse, gathering nodes, spoilage of food on the world clock, faction battles with standing and territory, standing for clearing the roads of outlaws and the Rootrot, the first playable loop's merchant and starter kit, the first-hour guide, and tavern dice against a real NPC. Every rule is server-authoritative C++; Blueprints and Project Settings only tune.

Shops, the Living Chronicle, farming and towns also live in this module but have their own pages: [NPC Shops and Haggling](NPC-Shops-and-Haggling), [Living Chronicle](Living-Chronicle), [Farms and Food](Farms-and-Food) and [Living Towns](Living-Towns). Settlements and founding are on [NPC Simulation](NPC-Simulation).

## What is in the module

| Folder | What it is | Page |
|---|---|---|
| `Battles/` | Faction battles, war banners, battle soldiers, faction standing and influence, kill standing | this page |
| `Chronicle/` | `UDAChronicleRecorder`, chronicle settings | [Living Chronicle](Living-Chronicle) |
| `Farming/` | Fields, plots, pens | [Farms and Food](Farms-and-Food) |
| `Gathering/` | Gather nodes (trees, rock, ore, herbs, salt) | this page |
| `Guide/` | First-hour guide | this page (summary) |
| `Hire/` | Hirelings: labour and guards | this page |
| `Loop/` | First playable loop: merchant saving, starter kit | this page |
| `Merchant/` | `ADAMerchant` general store stall | this page |
| `Perishables/` | Food spoilage | this page |
| `Settlements/` | `ADASettlement`, `ADAJobBoard` | this page (job board), [NPC Simulation](NPC-Simulation) (founding) |
| `Shops/` | NPC shops and haggling | [NPC Shops and Haggling](NPC-Shops-and-Haggling) |
| `Tavern/` | `ADATavernDiceTable` | this page |
| `Towns/` | Town ledger and growth | [Living Towns](Living-Towns) |
| root | `UDALivelihoodSettings`, `DALivelihoodPersistence`, `DALivelihoodTime` | this page |

## How it plays

1. **The job board.** Each town has a notice board. Press E on it to see the region's offers: supply orders from working NPCs who are out of an input ("Wanted: 6 x iron ore"), hungry people asking for food, and folk who want the roads cleared. Rewards come out of the asking NPC's own purse, held in escrow; deliveries are all or nothing.
2. **Hiring.** Walk up to a working NPC's home and hire them for 1 to 14 world days to labour (logs and stone pile up for you each world day) or, for soldiers, to guard (they fight on your side in battles). You pay the whole wage up front, from your wallet into their purse. NPCs who remember you harming someone refuse.
3. **Gathering.** Fell trees with an axe, mine rock, iron veins and salt with a pickaxe, pick herbs by hand. Nodes run out and regrow on the world clock.
4. **Spoilage.** Raw meat turns to spoiled meat after a world day; roast meat keeps three days, salt meat a season. Cooking and salting buy time.
5. **Faction battles.** Factions at war muster their living soldiers at the defender's settlement on a schedule. Pick a side at a war banner and fight the enemy's fielded soldiers by hand while the rest of the battle is resolved as dice. The fallen die for good. The outcome moves your standing with both factions and the factions' influence over the region.
6. **Clearing the roads.** Killing outlaws and deserters earns standing with the power they came from; killing Rootrot creatures earns standing with the Order of the Ashen Bell, the Rootwise and the Wellkeepers. Bosses count five times over.
7. **The first loop.** A new character gets an axe, three roast meat and 20 coin, sells logs and planks to the general store, and buys a pickaxe. The guide points the way.
8. **Tavern dice.** Stake coin on 2d6 against a real NPC who pays out of their own purse.

## Rules and numbers

### World time

Durations in livelihood rules are world hours, read through `DALivelihoodTime::GetWorldHours`: the NPC simulation's clock when it is running, otherwise real time scaled by `FallbackTimeRatio` (4.0). Spoilage, regrowth, hire contracts and battle intervals use it. Muster and dice rounds are real seconds, because they pace play.

### Job board and work orders

`ADAJobBoard` (`Settlements/DAJobBoard.h`) is the notice board. Interacting asks the server for the region's board; the answer arrives on the player's `UDAQuestComponent::OnBoardReceived`, and accepting and turning in go through the same component, so every quest rule applies. `Region` can be set, or left None to use the nearest `ADASettlement`'s region. The plain C++ board has an engine shape until a Blueprint gives it a mesh, so it is visible and traceable; the world populator places one in each town.

The offers are generated in `DAQuests` (`FDAQuestGenerator`). Work orders come from `TryWork`: a working NPC whose archetype has work recipes but who cannot make any of them asks for the inputs of its favourite (first) recipe. Tuning in DarkAge Quests (`FDAQuestRules`):

| Setting | Default | Meaning |
|---|---|---|
| `bWorkOrders` | true | Working NPCs who are out of an input post supply orders |
| `WorkOrderBatches` | 2 | An order asks for enough for this many crafts of the recipe it is stuck on |
| `MaxWorkOrderCount` | 12 | Most units in one order |
| `WorkDefaultUnitPrice` | 5 | Price per unit when the NPC's archetype does not trade the item |
| `WorkPremiumPercent` | 25 | What the NPC pays over its own price to have it brought to the door |
| `WorkPriority` | 0.6 | How pressing a work order is, against hunger (1..2) and safety or grievance (0..2) |

The asking NPC must be able to afford the reward, or it does not ask. The full quest system (deliver, hunt, grievances, escrow, turn-in, dialogue) is on [Quests](Quests).

### Hirelings (`FDAHireRules`)

Defaults from `FDAHireRules::MakeDefault()` and the struct (`Hire/DAHireRules.h`):

| Role | Daily wage | Labour | Guard |
|---|---|---|---|
| Labourer | 8 | yes | no |
| Cook | 12 | yes | no |
| Tanner | 14 | yes | no |
| Carpenter | 14 | yes | no |
| Smith | 20 | yes | no |
| Soldier | 18 | yes | yes |

Every role's labour yields 5 `Item_Log` and 5 `Item_Stone` per world day, taken from the land like a gather node, never from an NPC's stock. Farmers have no hire terms.

| Setting | Default | Meaning |
|---|---|---|
| `WealthPremiumPer100Coins` | 0.05 | A wealthy NPC asks 5% more per 100 coin it holds... |
| `MaxWealthPremium` | 1.0 | ...up to double |
| `HelpedDiscount` | 0.1 | 10% off for an employer it remembers helping it or its family |
| `GrudgeMinConfidence` | 0.3 | A remembered killing, assault or robbery by the employer at this confidence or more is a grudge |
| `MinDays` / `MaxDays` | 1 / 14 | Contract length in world days |
| `MaxHirelingsPerPlayer` | 3 | |
| `HireRangeCm` | 2500 | The employer must be this close (2D) to the NPC's home |
| `MaxStoredLabourDays` | 3 | Uncollected labour stops piling up after three days' worth |

Asking wage (`FDAHireLogic::AskingDailyWage`):

```
premium = min(MaxWealthPremium, WealthPremiumPer100Coins x NpcCoins / 100)
wage    = max(1, round(DailyWage x (1 + premium) x (1 - HelpedDiscount if helped)))
```

Example: a smith holding the preset 600 coins asks 20 x 1.3 = 26 coins a day.

Rules: the contract is wage x days, paid up front out of the employer's wallet into the NPC's own purse (this is the main road player coin takes into the NPC economy). The NPC accepts at its asking wage unless it holds a grudge (`EDAHireResult::Refused`). Labour accrues by whole world days worked. A finished contract stays until its labour is collected; a dead hireling's pile is lost with them. Dismissing a contract removes it with no refund. Hirelings have no body: deals are struck within range of the NPC's home, and a guard only counts in battles. A soldier who is hired is not fielded by its faction's muster.

Settings in DarkAge Livelihoods > Hirelings: `bHiringEnabled` (true), `HireCheckSeconds` (15 real seconds between contract passes), `HireRequestInterval` (0.5 s per player), `Hire` (the rules above).

### Gathering

`ADAGatherNode` with presets from `FDAGatherLogic::MakePreset` (`Gathering/DAGathering.cpp`):

| Kind | Tool | Yield per use | Charges | Regrows after |
|---|---|---|---|---|
| Tree | Woodcutting tool (axe) | 1-2 `Item_Log` | 6 | 48 world hours |
| Rock | Mining tool (pickaxe) | 1-2 `Item_Stone`, plus 1 `Item_IronOre` at 25% | 8 | 24 world hours |
| IronVein | Mining tool | 1-2 `Item_IronOre` | 5 | 72 world hours |
| HerbPatch | bare hands | 1-3 `Item_Herbs` | 3 | 12 world hours |
| SaltDeposit | Mining tool | 1-2 `Item_Salt` | 6 | 48 world hours |
| Custom | the node's own `CustomRules` | | | |

Struct defaults (`FDAGatherNodeRules`): `Charges` 5, `RegrowWorldHours` 12, `UseCooldownSeconds` 2.5 (real seconds between one player's uses). The required tool is a gameplay tag (`Item.Tool.*`) the wielded main-hand item must carry. Yields roll a loot table once per use; coin is ignored ("nature does not pay"). A spent node regrows to full once its time comes. Nodes without art get a placeholder shape. Iron veins and salt deposits can be found with a dowsing rod (`/dowse`, Mining skill) unless switched off per node. Gathering trains Woodcutting, Mining or Herbalism (see [Skills and Progression](Skills-and-Progression) and [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)).

NPCs do not gather. Raw materials reach NPCs only from players (and hides and meat from farm slaughter).

### Spoilage (Perishables)

| Setting (DarkAge Livelihoods > Perishables) | Default | Meaning |
|---|---|---|
| `bPerishablesEnabled` | true | Food and herbs go off over world time |
| `PerishablesCheckSeconds` | 10 | Real seconds between passes |
| `bSpoilNpcStock` | false | NPC stock spoils too (off until NPCs eat before food turns, or towns starve their own larders) |
| `FallbackTimeRatio` | 4.0 | World seconds per real second when the NPC simulation is not running |

Shelf lives are on the item (`SpoilsAfterWorldHours`, `SpoilsInto`), from `DAItemPresets.cpp`: raw meat 24 h into spoiled meat, roast meat 72 h, salt meat 2160 h (90 days), herbs 96 h, goat milk 48 h, bread 96 h, cabbage 240 h, egg 336 h, turnip 480 h; grain does not spoil.

`FDAPerishableLedger` remembers when each unit of a perishable item turned up in one inventory, oldest first. It is not told about every add and remove: `Reconcile` compares it with what the inventory holds, stamps new units "now" and takes missing units off the oldest batches (people eat and sell the oldest first), so every path that moves items is covered without hooking any of them. `FDAPerishables::Process` turns units past their shelf life into their spoiled form, or removes them if there is none or it will not fit. It works on any `FDAInventory`, a player's or an NPC's.

### Faction battles (`FDABattleRules`)

Defaults from `Battles/DABattleTypes.h`:

| Setting | Default | Meaning |
|---|---|---|
| `BattleIntervalWorldHours` | 12 | World hours between battles on one war front (3 real hours) |
| `FirstBattleWorldHours` | 0.5 | World hours after server start before the first battle on each front |
| `MinSoldiersPerSide` / `MaxSoldiersPerSide` | 3 / 12 | Fielded soldiers per side |
| `MaxActedPerSide` | 6 | Soldiers given a body per side when a player fights against that side |
| `MusterSeconds` | 90 | Real seconds to pick a side |
| `RoundSeconds` | 6 | Real seconds per dice round |
| `MaxRounds` | 30 | After this, the side holding more of its starting strength wins |
| `LethalityPerRound` | 0.12 | Casualties inflicted per round per point of strength |
| `BreakBelowShare` | 0.3 | A side breaks below 30% of its starting soldiers |
| `SoldierStrength` / `PlayerStrength` | 1 / 2 | Strength per soldier (or hired guard) and per player on the field |
| `FieldRadiusCm` | 6000 | Players must be this close to join and to count |
| `MinStandingToJoin` | -25 | A faction will not take a player below this standing |
| `StandingForWin` / `StandingForLoss` | 10 / 3 | Standing gained with your side |
| `StandingLostWithEnemy` | 8 | Standing lost with the side you fought, win or lose |
| `InfluenceForWin` / `InfluenceLostByLoser` | 15 / 10 | Region influence change (0..100 per faction per region) |

The war map is data: `+FactionWars=(A=...,B=...)` lines under `[/Script/DALivelihoods.DALivelihoodSettings]` in `Config/DefaultGame.ini`. The code declares no wars. Master ships three, marked as a proposal:

| Front | |
|---|---|
| `Faction_EmberCrown` vs `Faction_SteppeHosts` | Hearthcrown vs Saltgrass Hosts |
| `Faction_EmberCrown` vs `Faction_Wyrdkin` | Hearthcrown vs Barrow Clans |
| `Faction_GreyCloister` vs `Faction_Wyrdkin` | Order of the Ashen Bell vs Barrow Clans |

`Faction_FreeCompanies` (the Coinsworn Companies) is `FDABattleRules::NeutralFactionId`: mercenaries sell to whoever pays, so any pair naming them is ignored and they fight only as hirelings.

How a battle runs (`UDABattleSubsystem`):

1. Each pass (every `BattleCheckSeconds`, 2 real seconds), each front whose next battle time has come musters. Which faction attacks alternates with the interval count; if the first order cannot field both sides, the reverse is tried.
2. `MusterBattle(Attacker, Defender)` needs both factions at war, the front not already busy, and a settlement of the defending faction (the battle's region and place). Each side fields up to 12 living soldiers of its faction (preset role Soldier), skipping hired soldiers and soldiers already in a battle; with fewer than 3 on either side there is no battle.
3. Two `ADAWarBanner`s go up. During the muster, players join a side by pressing E on its banner (`JoinBattle`, refused as `UnknownBattle`, `BattleOver`, `OtherSide`, `Distrusted` below -25 standing, or `OutOfRange`). Joined players bring their active hired guards.
4. When a player fights against a side, up to 6 of that side's soldiers get bodies (`ADABattleSoldier`, enemy definition `Enemy_Soldier`) that fight only players on the other side. Everyone else fights as dice.
5. Every round, each side inflicts strength x 0.12 casualties on the other (the fraction is a chance of one more), unbodied soldiers first. Bodied soldiers die by hand; a bodied soldier is only taken by dice when no unbodied one is left on that side.
6. A side breaks below 30% of its starting soldiers, or after 30 rounds the side holding more of its starting strength wins.
7. Every soldier who falls dies for good in the simulation (`KillNpcBy`, with the player as killer when one landed the blow), so neighbours remember.
8. `ApplyOutcome` gives standing to the players who fought and moves influence in the region. Pressure on a region for a faction is the summed influence there of every faction at war with it.

`SettlementBaseInfluence` (50) is given to each settlement's own faction over its region when the server starts (and to settlements placed since a save).

### Faction standing and kill standing (`FDAKillStandingRules`)

Standing is per player per faction (0 = unknown), has no limit either way and grows more slowly past 100, in the same `FDAFactionLedger` battles use. Outside battles, the powers notice who clears their roads (`Battles/DAKillStanding.h`):

| Setting | Default | Meaning |
|---|---|---|
| `bEnabled` | true | |
| `OriginStandingPerLevel` | 0.2 | Standing with the power an outlaw or deserter came from, per enemy level (a level 3 outlaw gives 0.6) |
| `RootrotStandingPerLevel` | `Faction_GreyCloister` 0.15, `Faction_Rootwise` 0.1, `Faction_Wellkeepers` 0.05 | Per level, for anything Rootrot-touched |
| `BossMultiplier` | 5 | Bosses count five times over |
| `MaxPerKill` | 15 | Most standing one kill can give with one power |

```
delta(faction) = min(MaxPerKill, per-level value x max(1, level) x (BossMultiplier if boss))
```

Every player who took part in the kill gets the deltas (`ApplyKillStanding`, from the enemy kill event's participants). The admin command `da standing` shows or changes a player's standing.

### First playable loop

`UDALoopSettings` (Project Settings > Game > DarkAge First Loop):

| Setting | Default | Meaning |
|---|---|---|
| `bGiveStarterKit` | true | New characters get the kit once (remembered in their save) |
| `StarterItems` | 1 `Item_Axe`, 3 `Item_CookedMeat` | A bearded axe (fells trees and fights) and three roast meat |
| `bWearStarterGear` | true | Wear the first starter item that fits a regular gear slot (the axe) |
| `StarterCoins` | 20 | Enough for food, not for a pickaxe |

`ADAMerchant` is a trader's stall: it buys what players gather and craft and sells tools and food, from a finite saved purse and shelves, restocking and earning on the world clock (`FDAMerchantLogic` in `DAGameplay` has every rule). With no `Lines` set it uses `FDAMerchantPresets::MakeGeneralStore`:

| Item | Buys at | Sells at | Starting stock | Max stock | Restocks to | Per world hour |
|---|---|---|---|---|---|---|
| `Item_Log` | 2 | 4 | 0 | 40 | | |
| `Item_Stone` | 1 | 3 | 0 | 40 | | |
| `Item_IronOre` | 3 | 6 | 0 | 30 | | |
| `Item_Herbs` | 1 | 3 | 0 | 30 | | |
| `Item_Salt` | 2 | 5 | 0 | 30 | | |
| `Item_Hide` | 5 | 9 | 0 | 20 | | |
| `Item_Bone` | 1 | 3 | 0 | 30 | | |
| `Item_Plank` | 5 | 9 | 0 | 40 | | |
| `Item_IronIngot` | 12 | 20 | 0 | 20 | | |
| `Item_Leather` | 13 | 22 | 0 | 20 | | |
| `Item_OldKingsSilver` | 8 | 14 | 0 | 40 | | |
| `Item_Axe` | 20 | 45 | 2 | 6 | 2 | 0.5 |
| `Item_Pickaxe` | 20 | 45 | 2 | 6 | 2 | 0.5 |
| `Item_Dagger` | 15 | 35 | 1 | 6 | 1 | 0.25 |
| `Item_Spear` | 18 | 40 | 0 | 6 | | |
| `Item_LeatherJerkin` | 40 | 85 | 0 | 4 | | |
| `Item_CookedMeat` | 2 | 6 | 10 | 30 | 10 | 2 |
| `Item_Arrow` | 0 | 1 | 50 | 200 | 50 | 10 |

Other merchant properties: `InteractionRange` 250 cm, `ServerTradeRange` 400 cm, `RestockCheckSeconds` 10. Shelves and purse replicate to players near the stall (public prices, not secrets). The merchant is a stand-in for NPC shopkeepers, which follow the same rules (see [NPC Shops and Haggling](NPC-Shops-and-Haggling)). See also [First Playable Loop](First-Playable-Loop).

### First-hour guide

A quiet entry in the HUD tracker leads a new player through steps (`EDAGuideStep`): Homeland, SetOut, Shopkeeper, Gather, Craft, Job, with the way to the nearest one, and townspeople hint at it in greetings and talk. Settings (`UDAGuideSettings`): `bEnabled` true, `bAskForHomeland` false, `SetOutDistance` 3000 cm, `MaxPointDistance` 150000 cm, `CheckSeconds` 1.5, `PasserByHintSeconds` 45. Saved per player (section `DAGuide`), no rewards, with an off switch in Settings > Interface. Details on [First-Hour Guide](First-Hour-Guide).

### Tavern dice

`ADATavernDiceTable` (display name DA Tavern Dice Table): a player and an NPC each stake `WagerCoin` (10) on 2d6. The other side is a real, living NPC who lives nearby and pays out of their own purse above what their trade keeps back (`CoinReserve`): the host role (`HostRole`, default Cook) first, else any neighbour who can cover the stake. No coin is made or lost. `PerPlayerCooldownSeconds` 3. `OnDiceRoundPlayed(PlayerRoll, HouseRoll, CoinDelta)` fires on every machine near the table for dice and sound. No map has a table placed yet. Numbers and switches for dice in everyday life are in Project Settings > DarkAge World Dice (see [Dice and Checks](Dice-and-Checks)).

### Hunting

Hunting itself is in `DAEncounters` (animal brains, herds, butchery of corpses into hides, meat, bone, sinew and antler); see [Wildlife and Animals](Wildlife-and-Animals). `DALivelihoods` supplies spoilage of the meat and the tanner and cook recipes that use it.

## How it works

| Class | File | Role |
|---|---|---|
| `UDALivelihoodSettings` | [`DALivelihoodSettings.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/DALivelihoodSettings.h) | Project Settings > Game > DarkAge Livelihoods |
| `DALivelihoodTime` | [`DALivelihoodTime.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/DALivelihoodTime.h) | The world clock in hours |
| `DALivelihoodPersistence` | [`DALivelihoodPersistence.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/DALivelihoodPersistence.h) | Hire, faction and perishables save sections |
| `ADAJobBoard` | [`DAJobBoard.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Settlements/DAJobBoard.h) | Notice board actor |
| `FDAHireRules`, `FDAHireContract`, `FDAHireView`, `FDAHireLogic` | [`DAHireRules.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Hire/DAHireRules.h) | Pure hire rules |
| `UDAHireSubsystem` | `Hire/DAHireSubsystem.h` | Contracts, labour passes, saving |
| `UDAHireComponent` | `Hire/DAHireComponent.h` | Player-side requests |
| `FDAGatherNodeRules`, `FDAGatherLogic` | [`DAGathering.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Gathering/DAGathering.h) | Pure gathering rules |
| `ADAGatherNode` | `Gathering/DAGatherNode.h` | Placeable node |
| `FDAPerishableLedger`, `FDAPerishables` | [`DAPerishables.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Perishables/DAPerishables.h) | Pure spoilage rules |
| `UDAPerishablesSubsystem` | `Perishables/DAPerishablesSubsystem.h` | Passes over players and NPC stock |
| `FDABattleRules`, `FDABattle`, `FDABattleSide`, `FDAFactionLedger`, `FDABattleLogic` | [`DABattleTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Battles/DABattleTypes.h) | Pure battle rules and the standing and influence tables |
| `UDABattleSubsystem` | [`DABattleSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Battles/DABattleSubsystem.h) | Schedule, muster, rounds, outcomes, kill standing |
| `ADAWarBanner` | `Battles/DAWarBanner.h` | A side's banner; E to join |
| `ADABattleSoldier` | `Battles/DABattleSoldier.h` | A fielded soldier's body |
| `FDAKillStandingRules` | [`DAKillStanding.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Battles/DAKillStanding.h) | Standing for outlaw, deserter and Rootrot kills |
| `UDALoopSettings`, `UDALoopSubsystem` | `Loop/` | Starter kit, merchant saving |
| `ADAMerchant`, `FDAMerchantPresets` | `Merchant/DAMerchant.h` | General store stall |
| `UDAGuideSubsystem`, `UDAGuideComponent`, `FDAGuideLogic` | `Guide/` | First-hour guide |
| `ADATavernDiceTable` | `Tavern/DATavernDiceTable.h` | Dice against a real NPC |

Every system that touches NPCs reads and writes their simulation records (purse, inventory, memories) through `UDANpcSimulationSubsystem`, never an actor, and keeps players by the same stable key saving and the market use (`DALivelihoodKeys::PlayerKey`). Pure rules live in plain structs (`FDAHireLogic`, `FDAGatherLogic`, `FDAPerishables`, `FDABattleLogic`, `FDAKillStandingRules::Compute`) so they are tested without a world.

## Server authority and replication

- **No client authority.** Every request carries an ID (actor, NPC, contract, battle side). Prices, yields, items and outcomes are computed on the server from server state.
- **No minted coin.** Quest rewards and work orders come out of the asking NPC's purse. Hireling wages go from the player into the NPC's purse. Tavern stakes move between two purses. Battle soldiers carry no coin; a war pays standing and ground.
- **Raw materials come from the land**, never from an NPC's stock: gather nodes, butchery, a labourer's daily haul.
- Hiring uses validated server RPCs on `UDAHireComponent`: `Server_Quote`, `Server_Hire`, `Server_Collect`, `Server_Dismiss`, answered by `Client_Quote` and `Client_Result`; requests are rate limited by `HireRequestInterval`. Clients see contracts only as `FDAHireView` (text, no authority).
- Battle joins go through the war banner's server interaction, which checks the side, standing and range. Banners replicate the side's faction, the phase and both sides' numbers.
- Gather nodes check the tool, charges and the player's cooldown on the server and replicate only the charge count.
- Merchant shelves and purse change only through `UDAShopperComponent` requests on the server, all or nothing over the player's bag and purse.
- Spoilage runs on the server; clients just see their replicated inventory change.

## Data assets, settings and content

### Project Settings > Game > DarkAge Livelihoods (`UDALivelihoodSettings`)

| Category | Setting | Default |
|---|---|---|
| Perishables | `bPerishablesEnabled` | true |
| Perishables | `PerishablesCheckSeconds` | 10 s |
| Perishables | `bSpoilNpcStock` | false |
| Perishables | `FallbackTimeRatio` | 4.0 |
| Hirelings | `bHiringEnabled` | true |
| Hirelings | `HireCheckSeconds` | 15 s |
| Hirelings | `HireRequestInterval` | 0.5 s |
| Hirelings | `Hire` | `FDAHireRules::MakeDefault()` |
| Shops | `bShopsEnabled`, `ShopRangeCm` (600), `bShopPricesFollowMarket` (true), `ShopRequestInterval` (0.2 s), `ShopLedgerLogMinutes` (10) | see [NPC Shops and Haggling](NPC-Shops-and-Haggling) |
| Battles | `bBattlesEnabled` | true |
| Battles | `BattleCheckSeconds` | 2 s |
| Battles | `Battle` | `FDABattleRules::MakeDefault()` |
| Battles | `KillStanding` | `FDAKillStandingRules` defaults |
| Battles | `FactionWars` | from `Config/DefaultGame.ini` (three fronts) |
| Battles | `SoldierClass` | empty = bare `ADABattleSoldier` (a Blueprint child adds mesh and animations) |
| Battles | `SoldierDefinitionId` | `Enemy_Soldier` |
| Battles | `BannerClass` | empty = bare `ADAWarBanner` (a Blueprint child adds a flag) |
| Battles | `SettlementBaseInfluence` | 50 |

Other settings pages: DarkAge First Loop (`UDALoopSettings`), DarkAge Quests (work orders), DarkAge World Dice (tavern and haggling dice), the guide settings, DarkAge Chronicle, DarkAge Farming, DarkAge Towns.

## Saving

All sections ride the server checkpoint (`UDAPersistenceSubsystem`). Players are keyed by their online ID, and players with only a per-session ID are never saved.

| Section | Kind | Version | Holds |
|---|---|---|---|
| `DAHireContracts` | world | 1 | Every contract (employer key, NPC, task, wage, days, times, labour owed) and the next contract ID |
| `DAFactions` | world | 1 | Standing per player per faction, influence per region per faction, next battle time per war front |
| `DANpcPerishables` | world | 1 | NPC stock spoil ledgers |
| `DAPerishables` | player | 1 | The player's spoil ledger, in their own file next to the inventory it describes |
| `DAMerchants` | world | | Merchant shelves and purses (`UDALoopSubsystem`) |
| `DALoopStarter` | player | 1 | Whether the starter kit was given |
| `DAGuide` | player | 1 | Guide progress |

All times are on the world clock, which is saved too (`DAWorldClock`), so food keeps ageing and contracts keep running across a restart. A battle in progress is not saved: a restart ends it with no result and its soldiers are home, alive. Each codec is deterministic, checks every value, and refuses a bad section without touching live state.

## Console and admin commands

| Command | What it does |
|---|---|
| `DA.Battle.Muster <AttackerFaction> <DefenderFaction>` | Fields both war parties now (server only) |
| `da factions` | Lists faction IDs |
| `da standing [faction] [value \| +n \| -n] [player]` | Shows or sets a player's faction standing (no limit either way) |
| `da quests`, `da quest` | Quest and board views (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)) |
| `da npcset <target \| id> <food \| rest \| safety \| coin> <value>` | Changes an NPC's need or coin, to test hires, shops and work orders |
| `da timescale` | World speed for everything, spoilage included |

## Tests

Filter `DA.Livelihoods` (in `Source/DALivelihoods/Private/Tests/`):

| Prefix | Covers |
|---|---|
| `DA.Livelihoods.Hire.*` | `AskingWage`, `Judge` (grudges, roles, tasks), `Labour` (accrual and caps) |
| `DA.Livelihoods.Gathering.*` | `ChargesCooldownAndRegrowth`, `PresetsValidAndYieldKnownItems`, `RightToolForTheJob` |
| `DA.Livelihoods.Perishables.*` | `MeatSpoilsSaltMeatKeeps`, `CookingBuysTime`, `LedgerEatsOldestFirst` |
| `DA.Livelihoods.Battles.*` | `Wars`, `Join`, `Dice`, `StandingAndPressure`, `BodiesDieByHand` |
| `DA.Livelihoods.KillStanding.WhoCaresAndHowMuch` | Kill standing deltas, Rootrot powers, boss multiplier, cap |
| `DA.Livelihoods.Saving.*` | `HireContracts`, `Factions`, `Perishables` round trips and bad data |
| `DA.Livelihoods.Settlements.PlanHomes` | Seeded home scattering |
| `DA.Livelihoods.Guide.*` | `SetOut`, `Progress` |
| `DA.Livelihoods.Shop.*`, `DA.Livelihoods.Chronicle.*`, `DA.Livelihoods.Towns.*` | On their own pages |
| `DA.Quests.Work` | Work orders (in `DAQuests`) |

## Known gaps and open work

- **A battle in progress is lost on restart.**
- **Hirelings have no body.** Deals are struck within `HireRangeCm` of the NPC's home; a guard only counts in battles.
- **Only the enemy side gets bodies.** A player's own side fights as dice; friendly soldiers never stand next to them.
- **No friendly-fire rule** for battle soldiers of a hostile faction hit by players on their own side.
- **Plain C++ banner, soldier and job board have no mesh** until a Blueprint child adds one.
- **NPC stock does not spoil** (`bSpoilNpcStock` off) until NPCs eat before food turns.
- **Nav mesh** is needed for animals and soldiers to move.
- **Stale comment:** the `UDABattleSubsystem` header says standing and influence are not saved, but the `DAFactions` section is registered and saved on master.

## Related pages

- [NPC Simulation](NPC-Simulation) (settlements, presets, purses)
- [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family) (grudges)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling)
- [Living Chronicle](Living-Chronicle)
- [Farms and Food](Farms-and-Food)
- [Living Towns](Living-Towns)
- [Quests](Quests)
- [Wildlife and Animals](Wildlife-and-Animals)
- [Combat](Combat)
- Source: [`Source/DALivelihoods`](https://github.com/Raio-Core/DA/tree/master/Source/DALivelihoods), design notes [`Docs/TDD/12-Livelihoods.md`](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/12-Livelihoods.md)
