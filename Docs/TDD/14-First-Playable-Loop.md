# 14 · First Playable Loop

[← World Content](13-World-Content.md) | [TDD Overview](00-Overview.md)

The goal: ten minutes that are fun on their own. **Gather, craft, sell, fight, die, and lose something.**
Most of the systems already existed; this change wires them into one loop and adds the few missing pieces.

## The ten minutes

1. **Spawn.** A new character gets the starter kit once: a bearded axe (worn automatically) and three roast meat, plus 20d.
2. **Gather.** Walk up to a tree (`ADAGatherNode`, Kind = Tree), press **E**: logs go into the bag ("+2 Log" on the right of the screen).
3. **Craft.** Walk to a **workbench** (`ADACraftingStation`, Station.Workbench), press **E**: the crafting window lists what that bench makes. Saw Planks turns 1 log into 2 planks. Stay close until the bar fills; walking away stops the work and spends nothing.
4. **Sell.** Walk to the **merchant** (`ADAMerchant`), press **E**: sell planks (5d each, a log is only 2d), buy a pickaxe (45d) when you can afford it.
5. **Go further.** Pickaxe → iron veins → **forge** (smelt 2 ore into an ingot, 12d at the merchant), or a dagger if you have hunted leather.
6. **Fight.** Walk into the enemy spawn region. Wolves and bandits from the starter table.
7. **Die and lose something.** In a Partial-loot zone half your bag (and a quarter of worn gear) drops into **remains** where you fell; Tether slots never drop. You and your killer have 60 seconds alone with them, then anyone can take them; after 10 minutes they crumble with what is left. In a Full-loot zone everything but Tether drops and anyone may loot at once. Press **E** on the remains to open the loot window.

## What is new

| Piece | Where | What it does |
|---|---|---|
| Crafting stations | `DAGameplay/Crafting` | `ADACraftingStation` with a `Station.*` tag (Workbench, Forge, Tannery, Hearth, Alchemy; the screen is in [17-Crafting-Screen](17-Crafting-Screen.md)). A recipe needs the station named by a `Station.*` tag in its `RecipeTags`; the code preset recipes get a starter mapping (`FDACraftingRules::GetPresetStation`) so no preset table changed. The server checks the player's body is next to a matching station **when the craft starts and again when it finishes** (`UDAInventoryComponent`), else `EDAInventoryResult::MissingStation` and nothing is spent. Salt Meat stays a hand recipe. |
| Merchant | `DAGameplay/Merchant` (rules, shopper), `DALivelihoods/Merchant` (actor) | `FDAMerchantLogic`: pure buy/sell over a merchant state, a bag and a purse, all or nothing. Coin only moves between the two sides; the merchant pays only from its own purse. Every line buys below what it sells for (a list that doesn't is refused and the stall stays closed), so round-tripping always loses coin. The client sends the unit price its screen showed; a different price now is refused (`PriceChanged`). Small capped purse income and slow restock on the world clock are the only sources. `UDAShopperComponent` on the player state carries the RPCs (merchant, line index, count, expected price; never an item) and checks alive, range, rate and that the player's save has loaded. `IDAMerchantTrader` lets the NPC shopkeepers (paused branch `feature/shopkeepers-escorts`) plug into the same window later. |
| Merchant saving | `DAMerchantPersistence`, `UDALoopSubsystem` | World section `DAMerchants` in the same atomic checkpoint as the players, keyed by the merchant's level path. Only stock (with maker's marks), restock progress and purse are saved; prices and limits always come from the level. |
| Starter kit | `UDALoopSubsystem`, `UDALoopSettings` | Given once, a tick after login, only when the player's save has loaded (never to a Blocked player). Remembered in player section `DALoopStarter`. Project Settings > Game > DarkAge First Loop. |
| Remains you can search | `ADALootContainer` | Now `IDAInteractable` ("Search the remains") with a small query-only sphere so the prompt can find it without a mesh. Taking items still goes through `UDALooterComponent`. |
| Loop window and feed | `DAUI/Loop` | `UDAUILoopSubsystem` opens one window for stations, merchants and remains (E again or Esc closes it; it closes itself if you walk off, die or open the I/B/M/J window) and runs the feed: items gained and lost, coin, craft bar, and the server's answers ("You need the right tool in hand"). `UDAUISubsystem` was not changed. |

## Test map setup (needs the editor)

Use `Lvl_Hollow` or any small test level. Everything below is placed from **Place Actors** (search the class name). The station and merchant come with an engine cube or cylinder so they are visible and the E prompt finds them; swap in pack meshes with a Blueprint child later.

1. **Player start** where you want to spawn. Keep it outside the danger zone.
2. **Trees:** 3–4 `DAGatherNode`, Kind **Tree**. Give each a mesh (a tree from a pack, or an engine cylinder): the E prompt is a visibility trace, so a node with no mesh cannot be found. Add one **IronVein** and one **HerbPatch** a short walk away.
3. **Stations:** one `DACraftingStation` with Station Tag **Station.Workbench**, one with **Station.Forge**, optionally **Station.Tannery** and **Station.Hearth**. Leave Display Name empty to use the tag's name.
4. **Merchant:** one `DAMerchant`. Leave **Lines** empty for the starter general store, or fill your own (Buy Price must be below Sell Price). Purse Rules: 300d to start, 20d per world hour up to 400d.
5. **Safe town:** a `DAZoneRiskVolume` with Tier **Safe** around spawn, stations and merchant (no drops when you die there).
6. **Danger:** a second `DAZoneRiskVolume`, Tier **Partial** (or **Full**), and inside it one `DAEnemySpawnRegion` (Radius about 2000; Use Starter Table When Empty stays on).
7. **Market region (optional):** a `DAMarketRegionVolume` over the town if you also want the B order book.
8. Play in PIE with **Net Mode: Play As Client**, 2 players, to see loot from someone else's remains.

## Tests

- Stand-in build (plain C++ rules, g++ with stand-in headers): `DA.Gameplay.Loop`, `DA.UI.Loop`, plus the existing `DA.Gameplay.Inventory`.
- Editor only (needs gameplay tags): `DA.Gameplay.Loop.Crafting`.
- Run: `UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.Gameplay.Loop+DA.UI.Loop;Quit" -unattended -nullrhi -nosound`

## Known gaps

- Prices are fixed per line. The NPC shopkeepers branch has live prices driven by stock and the regional market; when it lands, retire `ADAMerchant` or make it the fallback.
- A player who dies with the loop window open just has it close; there is no corpse-run marker on the map yet.
- Saved players from before this change (no `DALoopStarter` section) get the kit once on their next login.
- Not built or played in the editor yet (see the PR for the risk list).
