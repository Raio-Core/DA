# First Playable Loop

The first playable loop is the set of systems a new player touches in their first session: spawn, gather, craft, trade, take a job, fight, die and lose something, respawn, and keep valuables in a bank. The goal set in the design notes was "ten minutes that are fun on their own: gather, craft, sell, fight, die, and lose something". Most of the parts already existed as separate systems; the loop change wired them together and added the few missing pieces (crafting stations, a merchant, a starter kit, searchable remains and one window for all of it).

This page describes what is on master today, end to end, and what is still missing. Design notes: [Docs/TDD/14-First-Playable-Loop.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/14-First-Playable-Loop.md). The CHANGELOG marks the loop entry "(unbuilt)", meaning it was written before a local compile; the owner has since compiled master and run the `DA.` tests. This page makes no claim about how each step feels in play.

---

## How it plays: the loop end to end

```mermaid
flowchart LR
    Spawn[Spawn<br/>starter kit] --> Gather[Gather<br/>tree, rock, vein, herbs]
    Gather --> Craft[Craft<br/>at a station]
    Craft --> Trade[Trade<br/>merchant, NPC shop, market]
    Trade --> Gather
    Spawn --> Job[Take a job<br/>board or talk]
    Job --> Fight
    Trade --> Fight[Fight<br/>spawn regions]
    Fight --> Die[Downed, then dead<br/>remains in Partial or Full zones]
    Die --> Respawn[Respawn<br/>nearest shrine]
    Respawn --> Gather
    Trade --> Bank[Bank vault]
```

### 1. Spawn

- On `Lvl_SunderedReach`, new players start on the overlook above the starting town (Lower Brant, 120 player starts; see [Docs/TDD/16-Starting-Town.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Starting-Town.md)). On `Lvl_Hollow`, at the player start in the grey-box arena.
- **Starter kit**, given once, a tick after login, only when the player's save has loaded (never to a blocked player) (`UDALoopSubsystem::TryGiveStarterKit`, `FDAStarterKit::Grant`):
  - `Item_Axe` x1 (the Bearded Axe: fells trees and fights), worn at once in the first empty regular gear slot that takes it (`bWearStarterGear`);
  - `Item_CookedMeat` x3 (roast meat);
  - 20 coin (`StarterCoins`).
  - All or nothing: if the items do not fit, nothing is given. Unknown item IDs are skipped so a renamed preset does not block every new player. Coin is clamped to the wallet's room.
  - Remembered in player section `DALoopStarter`. Players saved before this section existed get the kit once on their next login.
- **Character**: optional. With no creation screen yet, a player can create a character with `da.Character.Create` (name, homeland with +5 levels in two skills, looks). Without one, they play as before. See [Character Creation](Character-Creation).
- **First-hour guide**: the HUD tracker starts pointing at the first steps (set out, meet a shopkeeper, gather, craft, take a job). See [First-Hour Guide](First-Hour-Guide).

### 2. Gather

- Walk up to a gathering node (`ADAGatherNode`, kinds include Tree, Rock, IronVein, HerbPatch) and press **E**. The server checks the tool in hand (an axe for trees, a pickaxe for rock and ore, nothing for herbs) and puts the yield into the bag; the feed on the right of the screen shows it ("+2 Log").
- Gathering trains Woodcutting, Mining or Herbalism (see [Skills](Skills-and-Progression)).
- Nodes without art use the engine cone so they are visible and the prompt can find them.

### 3. Craft

- Walk to a **crafting station** (`ADACraftingStation`) and press **E**: the loop window lists what that station makes.
- A recipe needs the station named by a `Station.*` tag in its recipe tags. The code preset recipes have a starter mapping (`FDACraftingRules::GetPresetStation`): cooking, bread and bandages at the Hearth; tanning at the Tannery; planks, arrows, bows, spears, staves, wooden shields and the leather jerkin at the Workbench; smelting and metal gear at the Forge. Salt Meat stays a hand recipe.
- The server checks the player's body is next to a matching station **when the craft starts and again when it finishes** (`UDAInventoryComponent`); otherwise the answer is `MissingStation` and nothing is spent. Walking away stops the work and spends nothing.
- Example recipes (from [DAItemPresets.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Items/DAItemPresets.cpp)):

| Recipe | Inputs | Output | Seconds | Station |
| --- | --- | --- | --- | --- |
| Saw Planks (`Recipe_SawPlanks`) | 1 Log | 2 Plank | 5 | Workbench |
| Smelt Iron (`Recipe_SmeltIron`) | 2 Iron Ore | 1 Iron Ingot | 8 | Forge |
| Forge Dagger (`Recipe_Dagger`) | 1 Iron Ingot, 1 Leather | 1 Dagger | 10 | Forge |
| Forge Pickaxe (`Recipe_Pickaxe`) | 2 Iron Ingot, 1 Plank | 1 Pickaxe | 15 | Forge |
| Tan Hides (`Recipe_TanHide`) | 2 Hide | 1 Leather | 10 | Tannery |
| Roast Meat (`Recipe_CookMeat`) | 1 Raw Meat | 1 Roast Meat | 4 | Hearth |

- Crafting trains Smithing, Leatherworking, Woodworking or Cooking.

### 4. Trade

Three ways to turn goods into coin and back:

- **Merchant stall** (`ADAMerchant`, press E). A finite, saved purse and shelves. Every line buys below what it sells for (a list that does not is refused and the stall stays closed), so buying and selling back always loses coin. The client sends the unit price its screen showed; a different price now is refused (`PriceChanged`). The only coin sources are a small, capped purse income and slow restock on the world clock. Purse defaults (`FDAMerchantPurseRules`): 300 coin to start, 20 per world hour, income capped at 400; at most 100 units per trade. The general store preset (used when a merchant's `Lines` is empty, `FDAMerchantPresets::MakeGeneralStore`) includes:

| Item | Merchant buys at | Merchant sells at |
| --- | --- | --- |
| Log | 2 | 4 |
| Plank | 5 | 9 |
| Iron Ore | 3 | 6 |
| Iron Ingot | 12 | 20 |
| Hide / Leather | 5 / 13 | 9 / 22 |
| Bearded Axe / Pickaxe | 20 / 20 | 45 / 45 |
| Dagger | 15 | 35 |
| Roast Meat | 2 | 6 |
| Arrow | does not buy | 1 |

  So the TDD's ten-minute path holds: sell planks at 5 each (a log is only 2) until you can buy a pickaxe for 45.
- **NPC shops**: carpenters, smiths, tanners and cooks keep shops. Talking to one opens a Trade section in the talk window, at prices that follow their own stock and the regional market, paid purse to purse with nothing minted (see [NPC Shops and Haggling](NPC-Shops-and-Haggling)).
- **Regional market** (B): order books per market region with escrow and claims (see [Regional Markets](Regional-Markets-and-Coin)).

### 5. Take a job

- Read a **job board** in a town (E) or **talk** to a townsperson. Offers come from real NPC needs: food for the hungry, supply orders from producers who ran out of an input, hunts for the frightened and the wronged. Rewards come from the asking NPC's own purse. See [Quests](Quests).
- Quest log on **L**; the HUD tracker shows up to 3 jobs in hand.

### 6. Fight

- Walk into an enemy spawn region (`ADAEnemySpawnRegion`). On the Sundered Reach, every site that is not a settlement gets one: outlaw camps for sites with a faction, wilds otherwise, and boss lairs at the first four ruins (`Boss_GraftKnot`, `Boss_SealEater`, `Boss_PyreWarden`, `Boss_HillReturned`). On `Lvl_Hollow`, an outlaw camp and a wilds region from the populator, plus two regions placed by the level script that use the starter table.
- Combat is server-authoritative melee and archery with stamina, guard, parry and posture (see [Combat](Combat)). Kills credit hunt quests for every player who contributed at least 10 % (default `MinContributionShare`) and nearby partymates.

### 7. Die and lose something

- A first lethal hit puts a player into the **downed** state (20 seconds of bleedout by default, `DownedDurationSeconds`). Another player can help them up by staying beside them with E for 4 seconds; a heavy melee attack from a player finishes them off at once (switch `bHeavyAttackExecutes` in DarkAge Combat). Enemies leave downed players alone.
- On death, `UDAZoneRiskSubsystem::HandlePlayerDeath` applies the zone's tier (see [Zone Risk and Death Loot](Zone-Risk-Tiers-and-Death-Loot)):

| Tier | Bag drops | Worn gear drops (outside Tether) | Exclusive loot window | Remains last |
| --- | --- | --- | --- | --- |
| Safe | nothing | nothing | none | none |
| Partial | half (counted per item) | a quarter | 60 s for victim and killer | 600 s (10 min) |
| Full | everything | everything | none (anyone at once) | 600 s |

- The three **Tether** slots never drop in any tier.
- Dropped items go into **remains** (`ADALootContainer`) where the player fell: press E ("Search the remains") to open the loot window. Taking items goes through `UDALooterComponent`. When the remains crumble, anything left is gone.
- On the Sundered Reach, the whole map is a Partial zone by default (a huge `DAZoneRiskVolume` placed by the populator), each settlement site is a Safe zone (45 m half size), and each ruin is Full (35 m half size). On `Lvl_Hollow`, a Partial "Hollow Proving Grounds" zone covers the arena and a Safe "Hollow Shrine" zone covers the shrine at the centre.

### 8. Respawn

- After death, the character respawns after `RespawnDelay` (5 seconds by default on `ADACharacterBase`) at the nearest active `ADARespawnShrine` (160 cm in front of it and 92 cm up), or at a player start if there is none.
- Every populated settlement gets a shrine.

### 9. Bank

- Each populated settlement kit includes an `ADABankVault` ("[E] Open {vault name}"). The player's `UDABankComponent` (on the player state) holds a vault of 40 slots (`DefaultVaultSlots`) and stored coin.
- Deposits and withdrawals of items and coin are server RPCs that require a vault within reach (`FindVaultInReach`, 450 cm by default); item moves are all or nothing. The Bank tab in the game window shows the vault.
- The bank vault's contents do not appear in any save section on master (see Known gaps).

---

## Which maps

| Map | What sets it up | What is there |
| --- | --- | --- |
| `/Game/DarkAge/Maps/Lvl_SunderedReach` | `UDAWorldPopulatorSubsystem::PopulateSunderedReach` at begin play, from `Data/World/sundered_reach_sites.json`, when the level has no hand-placed respawn shrine. Plus editor scripts (settlements, starting town, terrain, chests and bells). | For each city, hold, town and village site: respawn shrine, bank vault, workbench, forge, tannery and hearth, a tree, rock, iron vein and herb patch, a merchant, a job board with the town's region, a milestone lore marker and a Safe zone; a settlement actor if none is placed nearby. For other sites: enemy spawn regions (and Full zones at ruins). A Partial zone over the wilds, and the weather driver. |
| `/Game/DarkAge/Maps/Lvl_Hollow` | `scripts/editor/build_hollow_level.py` (run in the editor) and `UDAWorldPopulatorSubsystem::PopulateHollow` at begin play (when no shrine is placed). | A 120 m grey-box arena with a ring wall, a six-house village, a ruined keep, cover and a raised boss platform. The script places a settlement (`Region_Hollow`, Ember Crown, radius 26 m) with farmers 3, labourers 2, soldiers 2 and one each of carpenter, smith, tanner and cook; a merchant; a forge, tannery, hearth and workbench; two trees, a rock, an iron vein and two herb patches (engine shapes); optional Dark Medieval props if installed; a nav mesh; two spawn regions; and a gate back to `Lvl_ThirdPerson`. The populator adds a shrine kit at the centre (shrine, bank, four stations, four nodes, merchant), a lore stone, Partial and Safe zones, an outlaw camp and a wilds region, and the weather driver. |

The "Hollow loop polish" change (PR 94, merged on master) updated `build_hollow_level.py` so `Lvl_Hollow` has a working village for the whole gather, craft, trade and quest loop, using the real roles of `DANpcArchetypePresets`, the real station tags and node kinds. The level was then rebuilt on master with that script.

The TDD also describes a hand setup for any small test level (player start, trees, stations, merchant, Safe and Partial zones, a spawn region, an optional market region), played in PIE with Net Mode "Play As Client" and two players to see looting someone else's remains.

---

## How it works: the pieces added for the loop

| Piece | Where | What it does |
| --- | --- | --- |
| Crafting stations | `DAGameplay/Crafting` ([DACraftingStation.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Crafting/DACraftingStation.h)) | `ADACraftingStation` with a `Station.*` tag (Workbench, Forge, Tannery, Hearth). Station checks at craft start and finish. |
| Merchant rules | `DAGameplay/Merchant` ([DAMerchantLogic.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Merchant/DAMerchantLogic.h), [DAShopperComponent.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Merchant/DAShopperComponent.h)) | `FDAMerchantLogic`: pure buy and sell over a merchant state, a bag and a purse, all or nothing. `UDAShopperComponent` on the player state carries the RPCs (merchant, line index, count, expected price; never an item) and checks alive, range, rate and that the player's save has loaded. `IDAMerchantTrader` lets other traders use the same window. |
| Merchant actor | `DALivelihoods/Merchant` ([DAMerchant.h](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Merchant/DAMerchant.h)) | `ADAMerchant`, with the general store preset. |
| Merchant saving | `DAMerchantPersistence`, `UDALoopSubsystem` | World section `DAMerchants` in the same checkpoint as the players, keyed by the merchant's level path. Only stock, restock progress and purse are saved; prices and limits always come from the level. |
| Starter kit | `UDALoopSubsystem`, `UDALoopSettings` ([DALoopSettings.h](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Loop/DALoopSettings.h)) | Given once; remembered in player section `DALoopStarter`. |
| Remains you can search | `ADALootContainer` ([DALootContainer.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Loot/DALootContainer.h)) | `IDAInteractable` ("Search the remains") with a small query-only sphere so the prompt can find it without a mesh. |
| Loop window and feed | `DAUI/Loop` ([DAUILoopWindow.h](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/Loop/DAUILoopWindow.h)) | `UDAUILoopSubsystem` opens one window for stations, merchants and remains (E again or Esc closes it; it closes itself if you walk off, die or open the I, B, M or J window) and runs the feed: items gained and lost, coin, the craft bar, and the server's answers ("You need the right tool in hand"). |

Systems the loop uses that have their own pages: items and inventory, equipment and Tether, stamina and combat, zone risk and death loot, regional markets, skills, quests, NPC shops, the bank, respawn shrines and the world populator.

### Keys on master

| Key | Opens |
| --- | --- |
| I | Character (bags, gear, three Tether slots) |
| B | Market |
| M | Map |
| J | Bounties |
| L | Quests (log) |
| H | Hirelings |
| K | Journal window for exploration (its own window, `JournalKey` in the journal settings) |
| E | Interact: nodes, stations, merchants, remains, job boards, NPCs, bank vaults |

---

## Data assets, settings and content

| Where | Settings |
| --- | --- |
| Project Settings > Game > DarkAge First Loop (`UDALoopSettings`) | `bGiveStarterKit` (true), `StarterItems` (`Item_Axe` x1, `Item_CookedMeat` x3), `bWearStarterGear` (true), `StarterCoins` (20). |
| `ADAMerchant` (per placed actor) | `Lines` (empty = general store), purse rules. |
| `ADACraftingStation` (per placed actor) | `StationTag`, optional display name. |
| `DAZoneRiskVolume` | Tier, priority, zone name. |
| Item and recipe presets | [DAItemPresets.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Items/DAItemPresets.cpp), `Content/DarkAge/Data/Items.json`. |
| World sites | `Data/World/sundered_reach_sites.json` (must be staged in packaged builds; the server logs an error if it is missing). |

---

## Saving

| Section | Kind | Holds |
| --- | --- | --- |
| Player record | Player | Inventory slots and wallet coins (core save record). |
| `DALoopStarter` | Player | Whether the starter kit was given. |
| `DAMerchants` | World | Merchant stock, restock progress and purse. |
| `DASkills`, `DACharacter`, `DAQuestLog`, `DAGuide`, `DAPerishables`, `DADiscoveries` | Player | Skills, character, quest log, guide progress, perishables, exploration finds. |

See [Server Persistence](Server-Persistence) for the checkpoint. PIE and offline sessions are not saved.

---

## Tests

| Filter | Covers |
| --- | --- |
| `DA.Gameplay.Loop` | `.Merchant.PlayerBuysMovesItemsAndCoin`, `.Merchant.PlayerSellsMovesItemsAndCoin`, `.Merchant.RefusalsChangeNothing`, `.Merchant.RestockAndIncomeAreCapped`, `.Merchant.RoundTripAlwaysLosesCoin`, `.Merchant.SaveRoundTripAndRetune`, `.StarterKit.AllOrNothing`, `.Crafting.StationRules` |
| `DA.Gameplay.Loop.Crafting` | Station checks (editor only, needs gameplay tags). |
| `DA.UI.Loop` | `.ClaimSecondsLeft`, `.FeedDiff`, `.MerchantRow`, `.RecipeRow` |
| `DA.Gameplay.Bank` | `.CoinsAndVaultReach`, `.DepositWithdrawItems`, `.TransferItemConservation` |
| `DA.Gameplay.Inventory` | Inventory rules the loop relies on. |

Run: `UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Loop+DA.UI.Loop;Quit" -unattended -nullrhi -nosound`, or `DA.` for everything. Related suites: `DA.Quests`, `DA.Livelihoods.Guide`, `DA.Gameplay.Character`.

---

## Known gaps and open work

From the TDD, the CHANGELOG and the code on master:

- **No character creation screen**: use `da.Character.Create`. The guide's homeland step is off until a screen exists.
- **Merchant prices are fixed per line.** NPC shopkeepers with live prices exist alongside; the TDD says to retire `ADAMerchant` or make it the fallback once those carry the load.
- A player who dies with the loop window open just has it close; there is **no corpse-run marker** on the map.
- **No save section for bank vault contents or worn gear was found in master's code**: the core player record holds bag slots and wallet coins, and the persistence TDD's planned `Equipment` section was never registered. Treat banked items and worn gear as not surviving a server restart until this is checked.
- **`Lvl_Hollow` has no job board**: the populator only places boards on Sundered Reach sites, so jobs there come from talking to NPCs.
- Job boards and gathering nodes use engine shapes until they get real meshes.
- Many pieces are marked "(unbuilt)" in the CHANGELOG (written before a local compile). The TDD says the loop was not built or played in the editor when written; the owner has since compiled master and run the `DA.` tests, but this page does not claim that each step has been played.
- Packaged builds: meshes named only in JSON (character and creature looks) are not cooked by themselves, and `Data/World` must be staged.

---

## Related pages

- [Quests](Quests)
- [First-Hour Guide](First-Hour-Guide)
- [Character Creation](Character-Creation)
- [Building](Building)
- [Combat](Combat)
- [Zone Risk and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Regional Markets](Regional-Markets-and-Coin)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Skills](Skills-and-Progression)
- [Server Persistence](Server-Persistence)
- [Roadmap and Open Pull Requests](Roadmap-and-Open-Pull-Requests)
- [Build and Test Guide](Build-and-Test-Guide)
