# NPC Shops and Haggling

Face-to-face trade with the people of the living world. Carpenters, smiths, tanners and cooks in the NPC simulation keep shops: a player who talks to one can buy the NPC's surplus straight out of the NPC's own stock, paying into the NPC's own purse, or sell the NPC its inputs out of that purse. Nothing is minted and nothing appears from nowhere. Prices start from each trade good's reference price (or the regional market's last trade, held inside the good's band) and move with the NPC's own stock, so a run on a shop makes it dearer and a glut makes it pay less. Every customer pays the same price at the same shop at the same moment, so players can't team up to buy through whoever would get the best one. Once in a while a customer can haggle: one d20 on the Haggling skill gets the shopkeeper talking shop for a few minutes, telling where their prices come from, how they will move and, on a good roll, what the goods fetch in other regions. It never changes a price.

Alongside the NPC shops, the first playable loop has a simpler stand-in, the town **merchant** (`ADAMerchant`), a stall with fixed price lines, a finite saved purse and slow restock. Both are covered here.

Modules: `DALivelihoods` (`Shops/`, `Merchant/`), `DASimulation` (`FDANpcShopPolicy`, `FDANpcTradePolicy` on `UDANpcArchetype`), `DAGameplay` (dice, haggle price maths, `FDAMerchantLogic`, `UDAShopperComponent`), `DAUI` (the Trade section of the talk window, the merchant window).

---

## How it plays

### NPC shop

1. Walk up to a shopkeeper (a carpenter, smith, tanner or cook) and talk to them (**E**). Talking sends you the shop: a **Trade** section opens in the talk window.
2. The header shows who they are ("Edda Wainwright, Wyrdkin tanner" style title), their hours ("Open 6:00 to 21:00", "Open day and night", or "Shut. Opens at 6:00"; world hours), whether they remember your kindness, whether they are talking shop with you and how much coin they can spend on buying.
3. Each line is one of their trade goods: "12 for sale, 14 each" and "Wants 6, pays 5 each (you have 3)". Prices shown are for the **next single unit**; buying more costs more each unit, selling more pays less each unit.
4. **Buy** sends the item, a count and the most you will pay in total (the price the screen showed). If the price moved past that (someone else traded first), nothing happens and you are told to look again (`PriceChanged`).
5. **Sell** sends the item, a count and the least you will take.
6. Coin and goods move between you and the shopkeeper only. The shop never sells the stock the NPC keeps for itself, and never buys more than it wants.
7. **Haggle** (a button in the Trade section): one d20 on your Haggling skill. Win, and for 5 minutes each line shows what they told you (depth 1 on a bare win, 2 at a margin of 5, 3 at a margin of 10 or a natural 20): the price they work from and whether it follows the market; then how many more units before the price climbs and how much the offer drops per unit; then the best price for the item in another region and where. Prices stay the same. Lose, and they will not hear more of it for 5 minutes, or 30 minutes after a natural 1. Every try trains Haggling, won or lost.
8. When the shop is shut you still see what they deal in and their hours, but nothing to buy or sell.
9. An NPC who remembers you killing, beating or robbing someone refuses to deal with you. One who remembers you helping someone rolls your haggles with advantage. They charge you what they charge everyone.

### Town merchant (first loop)

1. Every settlement site gets a merchant stall (`ADAMerchant`) from the world populator. Press **E**: "Trade with ..." opens the merchant window.
2. The general store buys gathered and worked goods (logs, stone, ore, herbs, salt, hides, bone, planks, ingots, leather, old king's silver) and some gear, and sells tools (axe, pickaxe, dagger), roast meat and arrows.
3. Each line has a fixed buy price and sell price, and a shelf. The merchant pays out of a finite purse that refills slowly; when the purse is thin, it cannot buy.
4. The window sends the unit price it showed; if the price differs on the server, nothing happens (`PriceChanged`).

---

## Rules and numbers

### Shop policy (`FDANpcShopPolicy` on `UDANpcArchetype::Shop`)

Source: [`DASimulation/Public/DANpcArchetype.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcArchetype.h). Data only; the rules are `FDAShopLogic`.

| Field | Default | Range | Meaning |
|---|---|---|---|
| `bKeepsShop` | false | | Players can trade with NPCs of this kind face to face. |
| `MarkupPercent` | 125 | 100..1000 | What the NPC asks per unit, as a share of the reference price, when it has plenty to sell. |
| `ScarcityPercent` | 175 | 100..1000 | The asking price climbs to this share of the marked-up price on the last unit it will part with. |
| `PlentifulUnits` | 10 | >= 1 | Units for sale at which the price no longer drops. |
| `bBuysFromPlayers` | true | | The NPC buys from players. |
| `BuyPercent` | 70 | 1..100 | What the NPC pays per unit, as a share of the reference price, when it holds none. Always below `MarkupPercent`. |
| `GlutPercent` | 50 | 1..100 | ... falling to this share of that on the last unit it still wants. |
| `OpenHour` | 6.0 | 0..24 | World hour the shop opens. Equal to `CloseHour` = always open. |
| `CloseHour` | 21.0 | 0..24 | World hour it shuts. Below `OpenHour` = open past midnight. |
| `FriendDiscountPercent` | 10 | 0..50 | No longer used: prices are the same for every customer. |

Preset shops (`DANpcArchetypePresets`, for every faction): carpenter, smith, tanner and cook keep shops (`bKeepsShop = true`); soldiers, labourers and farmers do not. The cook keeps the cookhouse open 5:00 to 23:00; the smith uses `MarkupPercent` 140 ("arms are dear and the smith knows it"). Everyone else uses the defaults.

### What a shop deals in

A shop deals **only** in its archetype's fixed `TradePolicy.Goods` (`FDANpcTradeGood`), the same entries its market trading uses. Goods added by trading for needs do not appear in the shop.

| Rule | Formula (`FDAShopLogic`) |
|---|---|
| Kept back for itself | `KeepBack = max(0, KeepStock, BuyUpTo)` |
| For sale | `ForSale = max(0, Held - KeepBack)` |
| Wanted | `Wanted = BuyUpTo > 0 ? max(0, BuyUpTo - Held) : 0` |

So a shop never both sells and buys the same item at once, and a player cannot pump coin out of one shop by trading back and forth.

Preset goods (`Good(item, KeepStock, BuyUpTo, BasePrice)`) for every trading archetype start with roast meat `(2, 4, 6)` and salt meat `(2, 4, 8)`, then each role adds:

| Role | Added goods (KeepStock, BuyUpTo, BasePrice) |
|---|---|
| Carpenter | Log (4, 10, 4), Bone (2, 6, 2), Plank (2, 0, 3), Arrow (0, 0, 1) |
| Smith | Iron Ore (4, 12, 6), Plank (2, 4, 3), Leather (1, 3, 12), Iron Ingot (3, 0, 14), Dagger (0, 0, 40), Sword (0, 0, 110), Axe (0, 0, 70), Spear (0, 0, 55), Pickaxe (0, 0, 60) |
| Tanner | Hide (4, 10, 6), Sinew (2, 6, 2), Fur (0, 0, 18), Leather (4, 0, 12), Leather Jerkin (0, 0, 90) |
| Cook (replaces the list) | Raw Meat (4, 12, 3), Salt (2, 6, 2), Roast Meat (3, 0, 6), Salt Meat (3, 0, 8) |

`MinSellPercent` and `MaxBuyPercent` keep their defaults (60 and 150) in the presets.

### Reference price

`FDAShopLogic::ReferencePrice(Good, MarketLastPrice)`:

- `Base = clamp(Good.BasePrice, 1, 10^9)`.
- If the regional market has no last trade (0), the reference is `Base`.
- Otherwise the market's last trade price clamped into `[max(1, Base x MinSellPercent / 100), Base x MaxBuyPercent / 100]` (capped at 10^9). The market can pull the price around, but only as far as the NPC itself would ever trade it.

The market price is the `LastTradePrice` of the item in the NPC's **home region**'s market (`UDAShopSubsystem::MarketPrice`), and only when `bShopPricesFollowMarket` is on (default true).

### Unit prices

Each unit is priced on its own; a bulk deal costs the sum of its units.

**Selling to the player** (`UnitSellPrice(Policy, Ref, SpareBefore)`):

```
ScarcityPct = 100                                                   if SpareBefore >= PlentifulUnits
            = 100 + (ScarcityPercent - 100) x (PlentifulUnits - SpareBefore) / (PlentifulUnits - 1)   otherwise
Price       = max(1, ceil(Ref x MarkupPercent x ScarcityPct / 10,000))
```

**Buying from the player** (`UnitBuyPrice(Policy, Ref, HeldBefore, BuyUpTo)`):

```
Held    = clamp(HeldBefore, 0, BuyUpTo - 1)
GlutPct = BuyUpTo > 1 ? 100 - (100 - GlutPercent) x Held / (BuyUpTo - 1) : 100
Price   = max(1, floor(Ref x BuyPercent x GlutPct / 10,000))
```

Worked examples with the presets and an empty market:

| Case | Numbers | Price |
|---|---|---|
| Smith sells a dagger, 10+ spare | Ref 40, markup 140%, scarcity 100% | 56 |
| Smith sells his last spare dagger | Ref 40, markup 140%, scarcity 175% | 98 |
| Smith buys iron ore, holds none | Ref 6, 70%, glut 100% | 4 |
| Smith buys iron ore, holds 11 of 12 wanted | Ref 6, 70%, glut 50% | 2 |

`QuotePlayerBuys` and `QuotePlayerSells` return -1 if the count is 0 or less, above `MaxUnitsPerTrade` (1000), or more than the shop has for sale or wants.

### Trades

`FDAShopLogic::PlayerBuys` checks, in order: NPC alive (`NotAlive`), keeps a shop (`NotAShop`), count 1..1000 (`BadCount`), the item is one of its goods (`NotTraded`), it has that many to spare (`NotEnoughStock`), the total is within the player's `MaxTotal` when one is sent (`PriceChanged`), the player can pay (`CannotAfford`), the player's bag has room (`NoRoom`). Then the items move NPC -> player and the coin player -> NPC.

`FDAShopLogic::PlayerSells` checks: alive, keeps a shop, `bBuysFromPlayers` (`NotWanted`), count, traded good, the player holds that many (`MissingItems`), it wants that many (`NotWanted`), the total is at least the player's `MinTotal` when sent (`PriceChanged`), the NPC can pay out of its **spendable** coin, which is everything above its trade `CoinReserve` (`ShopCannotAfford`), the player's purse has room (`NoRoom`), the NPC's inventory has room (`ShopNoRoom`). Then items move player -> NPC and coin NPC -> player.

Every other result left every purse and bag exactly as it was. The full list of `EDAShopResult` values: `Ok`, `Disabled`, `UnknownNpc`, `NotAlive`, `NotAShop`, `Closed`, `Refused`, `OutOfRange`, `NotTraded`, `NotEnoughStock`, `NotWanted`, `CannotAfford`, `ShopCannotAfford`, `NoRoom`, `MissingItems`, `ShopNoRoom`, `BadCount`, `PriceChanged`, `TooFrequent`, `HaggleLost`, `HaggleTooSoon`.

### Customer checks (`UDAShopSubsystem::CheckCustomer`)

Run before every view, buy, sell and haggle, in order:

| Check | Result on failure |
|---|---|
| `bShopsEnabled` and the NPC simulation running | `Disabled` |
| NPC alive | `NotAlive` |
| Archetype keeps a shop | `NotAShop` |
| Within `ShopRangeCm` (600) of the NPC's body if it has one out, else of its home location; a range of 0 skips this | `OutOfRange` |
| No grudge: the NPC does not remember this player killing, assaulting or robbing anyone with at least `GrudgeMinConfidence` (0.3, the hireling setting) | `Refused` |
| Open by world time (not required just to view) | `Closed` |

On success the subsystem also reports whether the NPC remembers this player helping someone (`FDAHireLogic::WasHelpedBy`), which makes them a friend. Memory is keyed by the player's lasting person number (`UDANpcSimulationSubsystem::GetPlayerPerson`), so it survives reconnects and restarts.

### Haggling

Numbers from `FDAWorldDiceRules` (Project Settings > Game > DarkAge World Dice; [DADndWorldInteractions.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Dice/DADndWorldInteractions.h)):

| Setting | Default | Range | Meaning |
|---|---|---|---|
| `HaggleDC` | 13 | 1..35 | What the customer's d20 must reach. A shopkeeper they have helped gives them advantage. |
| `HaggleBuyPercent` and the other three percents | 8, 15, 6, 12 | 0..50 | No longer used by shops. |
| `BargainSeconds` | 300 | >= 10 | Real seconds what a shopkeeper told a customer stays on their screen. |
| `HaggleRetrySeconds` | 300 | >= 10 | Real seconds before a shopkeeper will hear a customer who lost out again. |
| `HaggleInsultSeconds` | 1800 | >= 10 | ... after a natural 1. |
| `SkillLevelsPerPoint` | 10 | >= 1 | Skill levels for each +1 on the d20. |
| `MaxSkillBonus` | 12 | 0..30 | Most a skill can add. |
| `FailedTryTeaches` | 0.4 | 0..1 | What a failed try teaches, as a share of a successful one. |

The roll (`UDAShopSubsystem::Haggle`):

1. `CheckCustomer` with the shop open.
2. If a deal is already in force with this shopkeeper (talk or a refusal), `HaggleTooSoon`.
3. `RollD20(Modifier, HaggleDC, Advantage if friend)`. `Modifier = clamp(floor(HagglingLevel / 10), 0, 12)` (`FDAWorldDiceRules::ModifierForLevel`); level 1 adds nothing. A natural 20 always succeeds, a natural 1 always fails.
4. `FDAHaggleBook::Record`: won (and not a natural 1) = intel depth `FDAHaggleBook::DepthFor` (1 + margin / 5, up to 3; 3 on a natural 20) until now + `BargainSeconds`; lost = no deal until now + `HaggleRetrySeconds`, or `HaggleInsultSeconds` after a natural 1. Expired deals are dropped whenever a new one is recorded.
5. `FDASkillChecks::RecordTry(Player, "Check.Haggle", HaggleDC, bSuccess, "HaggleNpc_<id>")` teaches `Skill_Haggling` (90 XP per use; challenge level `(DC - 11) x SkillLevelsPerPoint` = 20 at DC 13; a failed try counts 0.4).
6. The player gets the roll as a notice: "Haggling: 12 + 3 = 15 against 13". On a win a fresh shop view follows.

**What a won haggle shows** (`FDAShopLogic::MakeIntel`, `FDAShopIntel` on each `FDAShopEntry`): depth 1, the reference price and whether it follows the market; depth 2, also units before the price climbs with scarcity and how much the offer drops per unit; depth 3, also the best bid or ask in another regional market and its region. Nothing about the customer goes into a price (`DA.Livelihoods.Shop.OnePriceForEveryone`). See [Docs/TDD/28-Fair-Economy-and-Audits.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/28-Fair-Economy-and-Audits.md).

The haggle book (`FDAHaggleBook`) is keyed by the player's lasting person number and the NPC ID, so logging out clears nothing; it is kept in memory only, so a server restart wipes the slate for everyone.

### Shop settings (`UDALivelihoodSettings`, Project Settings > Game > DarkAge Livelihoods > Shops)

| Setting | Default | Meaning |
|---|---|---|
| `bShopsEnabled` | true | Players can buy from and sell to NPCs whose archetype keeps a shop. |
| `ShopRangeCm` | 600 | How close the player must be to the shopkeeper's body (or home). 0 = no range check. |
| `bShopPricesFollowMarket` | true | Reference prices follow the regional market's last trade, inside each good's band. |
| `ShopRequestInterval` | 0.2 s | Smallest gap between one player's shop requests (`TooFrequent`). |
| `ShopLedgerLogMinutes` | 10 | How often the coin-in / coin-out ledger is logged. 0 = never. |

### Town merchant numbers

`FDAMerchantLine` (per line) and `FDAMerchantPurseRules` (per merchant), in [`DAMerchantTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Merchant/DAMerchantTypes.h):

| Field | Default | Meaning |
|---|---|---|
| `BuyPrice` | 0 | Coin the merchant pays per unit. 0 = does not buy. |
| `SellPrice` | 0 | Coin the player pays per unit. 0 = does not sell. |
| `Stock` | 0 | Units on the shelf (starting stock in the editor). |
| `MaxStock` | 20 | The merchant stops buying once the shelf holds this many. |
| `RestockTo` | 0 | Goods from elsewhere: the shelf slowly refills up to this. 0 = only what players sell. |
| `RestockPerWorldHour` | 0 | Units per world hour while below `RestockTo`. |
| `StartingCoins` | 300 | Purse the first time the merchant opens (no save yet). |
| `IncomePerWorldHour` | 20 | Coin added per world hour while the purse is below `IncomeCap`. The loop's only coin source besides what players hold. |
| `IncomeCap` | 400 | Income stops here. Coin players pay in is kept even above it. |
| `MaxUnitsPerTrade` | 100 (1..1000) | Most units one request may move. |

Actor settings on `ADAMerchant`: `InteractionRange` 250 cm, `ServerTradeRange` 400 cm, `RestockCheckSeconds` 10 (how often restock and income run; amounts are in world hours). Restock and income advance at most 24 world hours per pass, so a server that was off for a year does not dump a year of goods at once.

`FDAMerchantLogic::Validate` refuses (and the merchant stays closed with an error log) any setup with negative purse numbers, a line with no item, a repeated item, a negative number, a line that buys at or above what it sells for, or a line that neither buys nor sells. "A merchant that would let players mint coin is worse than no merchant."

The general store (`FDAMerchantPresets::MakeGeneralStore`, used when `Lines` is empty):

| Item | Buys at | Sells at | Stock | Shelf limit | Restock to | Per world hour |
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
| `Item_CookedMeat` | 2 | 6 | 10 | 30 | 10 | 2.0 |
| `Item_Arrow` | 0 (does not buy) | 1 | 50 | 200 | 50 | 10.0 |

Worked goods pay better than the raw goods that went in, so crafting is worth the walk to the bench.

---

## How it works

### NPC shops

| Type | File | Role |
|---|---|---|
| `FDAShopLogic` | [`DALivelihoods/Public/Shops/DAShopLogic.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Shops/DAShopLogic.h) | Pure rules over an NPC record and a player's bag and coin. |
| `UDAShopSubsystem` | [`DALivelihoods/Public/Shops/DAShopSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Shops/DAShopSubsystem.h) | Server world subsystem (game worlds, not clients): who, where, when; commits wallet, bag and NPC together; haggling; the ledger. |
| `UDAShopComponent` | [`DALivelihoods/Public/Shops/DAShopComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Shops/DAShopComponent.h) | A player's side of shops, created on each player state by the subsystem at login. |
| `FDAHaggleBook`, `FDAHaggleDeal` | [`DALivelihoods/Public/Shops/DAHaggleBook.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Shops/DAHaggleBook.h) | Who has haggled with whom, and until when. |
| `FDAShopView`, `FDAShopEntry`, `FDAShopLedger`, `EDAShopResult` | [`DALivelihoods/Public/Shops/DAShopTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Shops/DAShopTypes.h) | View, lines, totals, results. |
| `FDANpcShopPolicy`, `FDANpcTradeGood` | `DASimulation/Public/DANpcArchetype.h` | Data on the archetype. |
| `FDAWorldDiceRules`, `FDADndWorldLogic::HagglePrice` | `DAGameplay/Public/Dice/DADndWorldInteractions.h` | Haggle numbers and price maths. |
| `UDAUIDialogueWindow`, `DAUIShopLogic` | `DAUI` | The Trade section and its wording. |

**Shops keep no state of their own.** Stock and coin are the NPC's simulation record (`FDANpcRecord::Inventory` and `Coins`), saved with the world. The subsystem holds only the haggle book and the ledger.

```mermaid
sequenceDiagram
    participant C as Client (talk window)
    participant SC as UDAShopComponent (server side)
    participant SS as UDAShopSubsystem
    participant Sim as NPC record (DASimulation)
    C->>SC: Server_Buy(Npc, ItemId, Count, MaxTotal)
    SC->>SC: ShopRequestInterval passed? else TooFrequent
    SC->>SS: Buy(Player, Npc, ItemId, Count, MaxTotal)
    SS->>Sim: living NPC record
    SS->>SS: CheckCustomer (enabled, alive, shop, range, grudge, open)
    SS->>SS: reference price (good + home-region market), the same for every customer
    SS->>SS: FDAShopLogic::PlayerBuys on copies of NPC, bag, coin
    SS->>SS: commit: wallet RemoveCoins, bag CommitServerInventory (undo wallet if refused), NPC inventory and coins
    SS-->>C: Client_Result(Npc, ItemId, Ok, Total)
    SS-->>C: Client_View(fresh shop view)
```

Commit order for a player **buying**: take the wallet coin, commit the bag (giving the coin back if the bag refuses), then write the NPC's inventory and coins. For a player **selling**: commit the bag first (the player must really hand the goods over), then add wallet coin (restoring the bag if the purse refuses), then write the NPC. Both log at Verbose: `Shop: <player> bought N item from NPC id for total`.

`BuildView` builds an `FDAShopView` for one customer from the NPC's real stock and purse: title, open flag and hours, friend flag, seconds left on what a won haggle told them, `ShopCoins` (spendable coin, 0 if the NPC does not buy) and one `FDAShopEntry` per good (item, display name from the catalog, for-sale count and next-unit price (the same for everyone), what a won haggle told them (`Intel`), wanted count and next-unit price, and how many the customer carries). When shut, every count and price is zeroed.

Talking to a shopkeeper's body: `ADASimulationNpc::OnTalkNative` fires on the server; the subsystem ensures the player has a shop component and sends a fresh view. Non-shopkeepers just talk (the quest system answers that).

**Ledger** (`FDAShopLedger`): player coin into NPC purses (`CoinToNpcs`), NPC coin to players (`CoinToPlayers`), units sold to and bought from players, trades and refusals. Logged every `ShopLedgerLogMinutes` (`LogLedger`).

### Town merchant

| Type | File | Role |
|---|---|---|
| `ADAMerchant` | [`DALivelihoods/Public/Merchant/DAMerchant.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Merchant/DAMerchant.h) | The stall actor: `IDAInteractable` and `IDAMerchantTrader`. |
| `FDAMerchantLogic` | [`DAGameplay/Public/Merchant/DAMerchantLogic.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Merchant/DAMerchantLogic.h) | Pure rules: validate, initial state, player buys, player sells, advance time, apply a save. |
| `IDAMerchantTrader`, `UDAShopperComponent` | [`DAGameplay/Public/Merchant/DAShopperComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Merchant/DAShopperComponent.h) | The interface any merchant implements, and the player's request channel on `ADAPlayerState`. |
| `FDAMerchantPresets::MakeGeneralStore` | `DAMerchant.h` | The starter list. |

The client sends the merchant actor, a line index, a count and the unit price its screen showed (`RequestBuy` / `RequestSell`), never an item. `UDAShopperComponent::ServerTrade` checks: the actor is a real merchant (`InvalidMerchant`), `MinRequestInterval` 0.15 s since the last request (`TooFrequent`), the player has a living body (`NotAlive`), the body is within the merchant's `ServerTradeRange` 400 cm (`OutOfRange`), and the player's saved state is loaded (`NotReady`). The merchant then runs `FDAMerchantLogic` on copies of its state and the player's bag and coin, and commits only on `Ok`. Results go back with a reliable `Client_TradeResult` (requests are rate limited, so this cannot flood).

Shelves and purse replicate to every client (`ReplicatedLines`, `ReplicatedCoins`; they are public prices, not secrets), firing `OnStockChanged`. An item on a line that the catalog does not know is logged as a warning and cannot trade.

The comments in `ADAMerchant` and `FDAMerchantLogic` call it a stand-in for "the NPC-owned shops on the paused feature/shopkeepers-escorts branch"; the NPC shops above are now on master, and both exist side by side.

---

## Server authority and replication

- **NPC shops.** `UDAShopComponent` requests carry an NPC ID, an item, a count and a price limit (`RequestShop(Npc)`, `RequestBuy(Npc, ItemId, Count, MaxTotal)`, `RequestSell(Npc, ItemId, Count, MinTotal)`, `RequestHaggle(Npc)`), all reliable Server RPCs, each behind `ShopRequestInterval`. The client never names a price it pays, only the most it will pay or the least it will take (0 = whatever it costs now). Prices, stock and coin are read on the server from the NPC record. Answers come back by `Client_View(FDAShopView)` (fires `OnShopViewReceived`; the last view is kept in `GetLastView()`) and `Client_Result(Npc, ItemId, Result, Total)` (fires `OnShopResult`).
- The shop subsystem exists only on servers (`ShouldCreateSubsystem` refuses clients).
- **Merchant.** Requests carry a line index, a count and the expected unit price; the merchant decides everything from its own state. Its shelves and purse replicate to everyone.
- Neither path can create items or coin from a client value. The only coin sources are the merchant's capped income and the NPCs' one-time starting purses.

---

## Data assets, settings and content

| What | Where |
|---|---|
| Who keeps a shop, prices, hours | `Shop` (`FDANpcShopPolicy`) on each `UDANpcArchetype` asset, or the code presets. |
| What a shop deals in | `TradePolicy.Goods` on the archetype. |
| Spendable coin floor | `TradePolicy.CoinReserve`. |
| Shop switches | Project Settings > Game > DarkAge Livelihoods > Shops. |
| Haggle numbers | Project Settings > Game > DarkAge World Dice (saved in `Config/DefaultGame.ini`). |
| Grudge threshold | `Hire.GrudgeMinConfidence` (0.3) in DarkAge Livelihoods. |
| Merchant lines and purse | On each placed `ADAMerchant` (or the general store preset when `Lines` is empty). |

---

## Saving

| What | Saved? | How |
|---|---|---|
| NPC shop stock and coin | Yes | They are the NPC record, saved in the `DANpcSim` world section. |
| Haggle talk and refusals | No | In memory; a restart clears them. |
| Shop ledger | No | Logged only. |
| Merchant stock, restock progress and purse | Yes | `DAMerchants` world section (`UDALoopSubsystem`), keyed by the merchant's path in its level (`GetSaveKey`). On load, `FDAMerchantLogic::ApplySaved` keeps prices, shelf limits and restock from the placed actor (a designer may have retuned them) and stock, restock progress and purse from the save; saved stock above `MaxStock` is kept (nothing is destroyed); lines added since keep their configured stock; items no longer on the list are dropped and counted. |

---

## Console and admin commands

| Command | Does |
|---|---|
| `da npcset <target \| id> coin <value>` | Sets an NPC's coin (also food, rest, safety). See [Admin Suite and Debugging](Admin-Suite-and-Debugging). |
| `da inspect npc <id>` | Shows an NPC's state, including inventory and coin. |
| `da standing [faction] [value \| +n \| -n] [player]` | Faction standing (related to how NPCs treat a player). |

There is no admin command for shops or haggling themselves; `UDAShopSubsystem::LogLedger` is public for the console and tests.

---

## Related: other d20 world checks

The same `FDAWorldDiceRules` and `FDADndWorldLogic` drive other everyday rolls, covered elsewhere: lockpicking (`TryPickLock`), bandaging (`TryFieldTreat`, see [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality#bandaging-ability)), dowsing, and tavern dice. `ADATavernDiceTable` (DALivelihoods) plays 2d6 against the nearest NPC whose role is `HostRole` (default `Cook`), else any neighbour within `NeighbourhoodRadius` 6000 cm who can cover the stake above their `CoinReserve`; `WagerCoin` 10, `PerPlayerCooldownSeconds` 3, and `PlayTavernDiceRound` caps the wager at 500 and moves the coin between the two purses (a tie moves nothing). No map has a table placed yet (from the TDD).

`FDADndWorldLogic::TryHagglePrice` is an older one-shot haggle (with a lockout flag on a natural 1) used by the tests; NPC shops use `FDAHaggleBook` and `HagglePrice` instead.

---

## Tests

| Prefix | File | Covers |
|---|---|---|
| `DA.Livelihoods.Shop.*` | [`DAShopLogicTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/Tests/DAShopLogicTests.cpp) | `Hours`, `PricesFollowStock`, `NeverBuysAndSellsTheSameGood`, `PlayerBuys`, `PlayerSells`, `RoundTripLosesCoin`, `Entries`, `Haggle`, `HaggleBook` |
| `DA.Gameplay.DndWorld.*` | [`DADndWorldTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DADndWorldTests.cpp) | `HaggleBounds`, `HagglePrice`, `SkillModifier`, `Lockpick`, `TavernDiceConservation` |
| `DA.Gameplay.Dice.*` | `DADiceTests.cpp` | `D20AndExpressions`, `Curved264BellCurve` |
| `DA.Gameplay.Loop.Merchant.*` | [`DALoopTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DALoopTests.cpp) | `PlayerBuysMovesItemsAndCoin`, `PlayerSellsMovesItemsAndCoin`, `RefusalsChangeNothing`, `RestockAndIncomeAreCapped`, `RoundTripAlwaysLosesCoin`, `SaveRoundTripAndRetune` |
| `DA.UI.Shop.*` | DAUI tests | `Buttons`, `Words` |
| `DA.UI.Loop.MerchantRow` | DAUI tests | Merchant window row logic. |

---

## Known gaps and open work

- Shops deal only in `TradePolicy.Goods`. Farm food and other goods an NPC trades "for needs" on the market never show up in its shop.
- Market-following prices need a market region whose ID equals the NPC's `HomeRegion`; with no `DAMarketRegion` assets on master, shops always use `BasePrice`.
- What haggles told and refusals are not saved; a restart clears every haggle and refusal.
- Shop range falls back to the NPC's **home** location when it has no body out, so a player can trade at a shopkeeper's home while the shopkeeper is elsewhere in the simulation.
- `UDAFableRenownSubsystem::GetMerchantPriceMultiplier` returns 1 for everyone: renown changes who deals with you, not prices.
- The town merchant and the NPC shops are separate systems with separate rules; the merchant's comments still describe the NPC shops as a paused branch.
- TDD 12 still labels shops "(unbuilt)"; they are on master (see CHANGELOG).

---

## Related pages

- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)
- [NPC Simulation](NPC-Simulation)
- [First Playable Loop](First-Playable-Loop)
- [Quests](Quests)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
