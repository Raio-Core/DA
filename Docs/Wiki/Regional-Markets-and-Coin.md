# Regional Markets and Coin

DarkAge's player-driven economy. Coin is a plain whole number held by a wallet next to the bag (not an item), and each market region has its own order book run entirely on the server: players and NPCs place limit buy and sell orders for the same item IDs, into the same books, under the same escrow, fee and tax rules. Trades settle into **claims** that the trader collects, so a trade settles even when the other side is offline, has full bags or is an NPC that is not loaded. Goods cannot be moved between regions through the market; hauling them is gameplay. Coin is conserved: nothing is minted except from a short list of defined sources, and fees and tax leave the economy as sinks.

Module: `DAGameplay` (`Public/Economy`, `Public/Market`), with NPC trading in `DASimulation` (`DANpcTrader`, `DANpcMarketEconomy`) and the screen in `DAUI` (`UDAUIMarketPanel`).

---

## How it plays

1. Walk into a market town. Each town that has a market is wrapped in an `ADAMarketRegionVolume`; standing inside it puts you in that region. You can only trade in, and only see data for, the region you stand in.
2. Press **B** to open the Market screen. Browse the region's items (a paged list with best bid, best ask and last trade price), open one item to see the top price levels on each side, place an order, see your own orders and what is waiting to be collected.
3. **Sell order:** choose the item, a unit price and a quantity. The items leave your bag at once (escrow), plus a listing fee for any part that does not sell straight away. If a buyer is already bidding at or above your price, you sell immediately at **their** price.
4. **Buy order:** the coin (unit price x quantity) leaves your purse at once, plus a listing fee on the part that rests. If a seller is already asking at or below your price, you buy immediately at **their** price, and the difference is refunded.
5. Whatever does not fill rests on the book until someone matches it or you cancel. Orders are good until cancelled.
6. **Cancel** returns the remaining escrow (items, or the unused coin) to your claims. The listing fee is not refunded.
7. Proceeds, bought items and refunds wait as claims in that region and drop into your bags automatically: when you enter the region, after you place or cancel, and whenever one of your orders trades while you are there. If your bags are full, whatever does not fit keeps waiting.
8. Sales tax is taken from the seller's proceeds.
9. Coin shows in the UI as pounds, shillings and pence (`3 4s 2d`); it is stored as whole pennies.

---

## Rules and numbers

### Coin

| Rule | Value | Where |
|---|---|---|
| Unit | one whole number of the smallest coin (`int64`) | [`DACoinPurse.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Economy/DACoinPurse.h) |
| Purse cap | `FDACoinPurse::MaxCoins` = 10^15 | Far above any sane balance, so sums of capped prices can never overflow `int64`. |
| `Add(Amount)` | Fails, changing nothing, if `Amount < 0` or it would pass the cap | |
| `Remove(Amount)` | Fails, changing nothing, if `Amount < 0` or more than the purse holds | |
| Display | 12 pence per shilling, 20 shillings per pound (`DAUIFormat::PencePerShilling`, `ShillingsPerPound`) | A UI choice, not a game rule. |
| Typed prices | `DAUIFormat::ParseCoins`: a lone number is pence; otherwise parts like `3l 4s 2d` in any order (`p` or `d` for pence). | Also used by the admin coin commands (`DAAdmin::ParseCoins`). |

Why coin is not an item (from the TDD and the `FDACoinPurse` comment): market sums are large and would not fit stack sizes or `int32`; receiving payment must never fail for lack of bag space or weight, so a trade never has to be undone halfway; and a single 64-bit number cannot overflow or round. If physical coin is wanted later, the TDD suggests an item that converts to and from the purse.

### Market tuning (per region, `FDAMarketTuning`)

Set on each `UDAMarketRegionDefinition` asset ([DAMarketTypes.h](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Market/DAMarketTypes.h)). 100 basis points = 1%.

| Field | Default | Range | Meaning |
|---|---|---|---|
| `ListingFeeBasisPoints` | 100 (1%) | 0..10000 | Fee on the coin value of the part of an order that **rests** on the book. Paid on placement, never refunded. Immediate fills pay none. |
| `MinListingFee` | 0 | >= 0 | Smallest listing fee for any order that rests. |
| `SalesTaxBasisPoints` | 200 (2%) | 0..10000 | Tax on each sale, taken from the seller's proceeds, rounded down. |
| `MaxOrdersPerTrader` | 50 | 1..1000 | Most open orders one trader may have in this region. |
| `MaxUnitPrice` | 1,000,000,000 | >= 1 | Highest unit price, also capped by the hard limit. |
| `MaxOrderQuantity` | 1,000,000 | 1..1,000,000 | Largest quantity in one order, also capped by the hard limit. |

Hard caps on `FDARegionalMarket`, applied over any tuning so sums cannot overflow:

| Constant | Value |
|---|---|
| `HardMaxUnitPrice` | 10^9 |
| `HardMaxQuantity` | 1,000,000 (matches `FDAInventory::MaxRequestCount`) |
| `MaxSummaryDepth` | 10 price levels each side |
| `MaxListingsPerQuery` | 50 items per page |

Formulas:

- `BasisPointsOf(Value, Bp) = floor(Value x Bp / 10000)`, computed as `(Value / 10000) x Bp + ((Value % 10000) x Bp) / 10000` so it never overflows.
- Listing fee = `max(BasisPointsOf(UnitPrice x RestingQty, ListingFeeBasisPoints), clamp(MinListingFee, 0, 10^9))` when `RestingQty > 0`, else 0.
- Sales tax per fill = `BasisPointsOf(FillPrice x FillQty, SalesTaxBasisPoints)`. The seller's claim gets `FillValue - Tax`.
- Buyer refund per fill (incoming buy only) = `(LimitPrice - FillPrice) x FillQty`.

Example: a sell order for 10 iron ingots at 20 each, nothing bid. All 10 rest: listing fee 1% of 200 = 2 coin. Later a buyer takes all 10 at 20: tax 2% of 200 = 4, the seller's claim gets 196.

### Order rules

- **Limit orders only**, good until cancelled. Each has an item ID, side (`EDAMarketSide::Buy` or `Sell`), unit price, quantity, owner, and a sequence number for time priority.
- **Validation** (`ValidateRequest`), in order: trader ID valid (`InvalidTrader`); side is Buy or Sell; item ID is a known item (`UnknownItem`); `0 < UnitPrice <= GetMaxUnitPrice()` (`InvalidPrice`); `0 < Quantity <= GetMaxOrderQuantity()` (`InvalidQuantity`).
- **Matching** happens at placement, on the server: price first, then time. The incoming order walks the opposite side best first, trading at each **resting** order's price as far as its own limit allows. Partial fills are normal; any remainder rests.
- **Self-trade is rejected.** If the walk meets the trader's own resting order, the whole placement fails with `SelfTrade` and nothing changes.
- **Order limit:** an order that would rest when the trader already has `MaxOrdersPerTrader` open orders fails with `TooManyOrders`. An order that fills completely is allowed regardless.
- **Escrow, all or nothing** (`TakeEscrow`): check coin (`UnitPrice x Quantity` for a buy, plus the fee) and items first; take coin, then items, undoing the coin if the items fail. A sell order escrows the full quantity of items; a buy order escrows its own limit price for the full quantity.
- **Settlement** never touches accounts: the buyer's claim gets the items, the seller's claim gets the proceeds less tax, and an incoming buyer's claim gets the refund. A fully filled resting order is removed.
- **Cancel** (`CancelOrder`): only the owner (`NotOrderOwner` otherwise; `UnknownOrder` if gone). A buy returns `UnitPrice x Remaining` coin to claims; a sell returns `Remaining` items.
- **Collect** (`Collect`): coin first, as much as the purse can hold (`GetCoinRoom`); then each claimed item, the largest count that fits (a binary search over `CanAddItem`, since fitting is monotonic). The rest keeps waiting. `bSomethingLeft` says whether anything remains. Nothing moved returns `NothingToCollect`.

### Result codes (`EDAMarketResult`)

`Success`, `UnknownRegion`, `WrongRegion` (not standing in that region), `UnknownItem`, `InvalidPrice`, `InvalidQuantity`, `NotEnoughItems`, `NotEnoughCoins`, `TooManyOrders`, `UnknownOrder`, `NotOrderOwner`, `SelfTrade`, `InvalidTrader`, `NothingToCollect`, `RateLimited`, `NoAuthority`, `MarketClosed` (appended last so saved enum values never shift: saved orders still loading, saved data failed its checks, or this player's own record is not loaded). Every failed operation leaves accounts and the book untouched.

### Player request limits (`UDAMarketComponent`, Blueprint defaults)

| Property | Default | Meaning |
|---|---|---|
| `RequestsPerSecond` | 4.0 (min 0.1) | Token bucket refill rate, shared by every market request. |
| `RequestBurst` | 10 | Most requests back to back. |
| `SummaryDepth` | 5 (1..10) | Price levels each side in an item summary. |
| `ListingsPageSize` | 25 (1..50) | Items per listings page. |
| `MaxOrdersInReply` | 100 (1..200) | Most of the player's own orders sent in one reply. |

---

## How it works

### Classes

| Type | File | Role |
|---|---|---|
| `FDACoinPurse` | [`Public/Economy/DACoinPurse.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Economy/DACoinPurse.h) | A coin amount with add/remove that fail cleanly. Used by players and NPC records. |
| `UDAWalletComponent` | [`Public/Economy/DAWalletComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Economy/DAWalletComponent.h) | A player's coin on `ADAPlayerState`: server-only changes, owner-only replication. |
| `FDATraderId` | [`Public/Market/DAMarketTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Market/DAMarketTypes.h) | Who owns an order: kind (`Player` or `Npc`) plus a stable key. |
| `FDAMarketAccount` | [`Public/Market/DAMarketAccount.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Market/DAMarketAccount.h) | Interface for anyone who trades: count/add/remove items, read/add/remove coin, coin room. Each call fully succeeds or changes nothing. |
| `FDAInventoryMarketAccount` | same | An account over a plain `FDAInventory` and `FDACoinPurse`. NPCs and tests use this. |
| `FPlayerMarketAccount` | `Private/Market/DAMarketComponent.cpp` | The player's account over their inventory and wallet components, so replication and change events fire as usual. |
| `FDARegionalMarket` | [`Public/Market/DARegionalMarket.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Market/DARegionalMarket.h) | One region's market as plain data: books (`FDAMarketItemBook`), orders, claims, fee totals, and every rule. No actor, world or UObject. |
| `UDAMarketRegionDefinition` | [`Public/Market/DAMarketRegionDefinition.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Market/DAMarketRegionDefinition.h) | Primary data asset (`DAMarketRegion`): `DisplayName` and `Tuning`. |
| `UDAMarketSubsystem` | [`Public/Market/DAMarketSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Market/DAMarketSubsystem.h) | Server world subsystem holding one `FDARegionalMarket` per region; the single entry point for trading. |
| `UDAMarketComponent` | [`Public/Market/DAMarketComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Market/DAMarketComponent.h) | The player's door to the market on `ADAPlayerState`: request RPCs, region check, rate limit, replies, auto-collect. |
| `ADAMarketRegionVolume` | [`Public/Market/DAMarketRegionVolume.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Market/DAMarketRegionVolume.h) | Trigger volume that puts a player in a region while their pawn is inside. |
| `FDANpcTrader`, `IDANpcMarketPort` | [`DASimulation/Public/DANpcTrader.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcTrader.h) | How an NPC shops on a market. |
| `FDANpcMarketLimits`, `FDANpcRegionTradeState` | [`DASimulation/Public/DANpcMarketEconomy.h`](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/DANpcMarketEconomy.h) | Per-region caps and price memory for NPC trading. |
| `UDAEconomySubsystem`, `FDAEconomyLedger`, `FDAEconomySnapshot` | `Public/Economy/DAEconomySubsystem.h`, `DAEconomyLedger.h` | The economy dashboard. |

### Regions and IDs

A region's ID is its `DAMarketRegion` asset name (for example `MarketRegion_Heartland`). Region assets are scanned under `/Game/DarkAge` (`+PrimaryAssetTypesToScan=(PrimaryAssetType="DAMarketRegion",...)` in `Config/DefaultGame.ini`); the header suggests `Content/DarkAge/Market/` and the TDD `Content/DarkAge/Markets/`. Do not rename a shipped region asset. `UDAMarketSubsystem::EnsureRegionsRegistered` loads every region asset synchronously on the server at world begin play and calls `RegisterRegion(Id, Tuning)` once each. `RegisterRegion` can also be called from code; calling it again for an existing region only retunes it.

Place an `ADAMarketRegionVolume` around each market town and set its `Region` (an `FPrimaryAssetId` picked from `DAMarketRegion` assets). On the server, a pawn entering the volume calls `SetCurrentRegion` on its player's market component; leaving calls `LeaveRegion`. Volumes for different regions should not overlap; if they do, the most recently entered wins. A pawn spawned inside a volume may overlap it before it has a player state, so the component re-checks overlapping volumes when its player state gets a new pawn (`HandlePawnSet` -> `RefreshRegionFromPawn`). **With no volumes placed, nobody can trade.**

### Trader IDs

| Trader | Key | Stable? |
|---|---|---|
| Player | The online unique net ID as a string (`UDAMarketComponent::MakeTraderId`) | Yes, across sessions. |
| Player without an online ID (offline standalone, PIE) | `Session_<PlayerId>` (`FDATraderId::SessionFallback`) | No. `IsPersistable()` is false, so nothing keyed by it is ever saved. Fine for PIE and tests, not for a live server. |
| NPC | `Npc_<NpcId>` (`FDANpcTrader::MakeTraderId`) | Yes: NPC IDs are never reused. |

The persistence layer keys saved players by the same `MakeTraderId`, so markets and saves always agree on who someone is.

### Trading path

```mermaid
sequenceDiagram
    participant C as Owning client
    participant MC as UDAMarketComponent (server)
    participant MS as UDAMarketSubsystem
    participant RM as FDARegionalMarket
    C->>MC: ServerPlaceOrder(Region, ItemId, Side, Price, Qty)
    MC->>MC: token bucket (RateLimited)
    MC->>MC: CheckRegion: Region == CurrentRegionId, region exists, player record loaded
    MC->>MC: ItemId typed DAItem?
    MC->>MS: PlaceOrder(Region, PlayerAccount, Request)
    MS->>MS: server world? region known? region open? catalog?
    MS->>RM: PlaceOrder: validate, plan matches, escrow+fee, settle to claims, rest remainder
    MS-->>MC: OnTradeExecuted(Region, Fill) for every fill (all components listen)
    MC-->>C: ClientTrade(Fill) with the other side's ID stripped
    MC-->>C: ClientOrderPlaced(Result)
    MC->>MS: Collect(Region, PlayerAccount) -> bags and purse
    MC-->>C: ClientCollected(Result)
```

`OnTradeExecuted` (native, server) fires after the market is consistent again, once per fill. Every player's market component listens; a component whose player was the buyer or seller sends the notice (with the other side blanked) and, if the player stands in that region, collects at once. Listeners must not place or cancel orders from inside the broadcast.

### Visibility

Players get summaries on request, for their current region only, and never whole books:

| Request | Server RPC | Reply |
|---|---|---|
| `RequestPlaceOrder(RegionId, ItemId, Side, UnitPrice, Quantity)` | `ServerPlaceOrder` | `ClientOrderPlaced(FDAMarketPlaceResult)`: resting order ID (0 if fully filled), filled quantity, resting quantity, listing fee. |
| `RequestCancelOrder(RegionId, OrderId)` | `ServerCancelOrder` | Collect result. |
| `RequestCollect(RegionId)` | `ServerCollect` | `ClientCollected(FDAMarketCollectResult)`: coin collected, items collected, whether anything is left. |
| `RequestItemSummary(RegionId, ItemId)` | `ServerItemSummary` | `ClientItemSummary(FDAMarketItemSummary)`: top `SummaryDepth` bid and ask levels (price, total quantity, order count; owners never shown), last trade price, traded quantity. |
| `RequestListings(RegionId, Offset)` | `ServerListings` | `ClientListings(RegionId, Offset, TArray<FDAMarketListing>)`: items with a book, sorted by ID, with best bid, best ask, last trade. |
| `RequestMyOrders(RegionId)` | `ServerMyOrders` | `ClientMyOrders(RegionId, Orders, Claims)`: the player's own open orders (oldest first, up to `MaxOrdersInReply`) and waiting claims. |

All replies are reliable client RPCs and also fire the matching `On*` event on the server/listen host. Rejections use the unreliable `ClientRequestRejected(EDAMarketResult)` -> `OnRequestRejected`.

---

## NPC market trading

NPCs trade through exactly the same code with no actor. The simulation wraps each NPC record's `FDAInventory` and `FDACoinPurse` in an `FDAInventoryMarketAccount` with `FDATraderId::Npc("Npc_<id>")` and goes through `UDAMarketSubsystem` (a `FWorldMarketPort`), so NPC trades fire the same events players listen to and obey the same escrow, fees, tax and limits.

**When:** `UDANpcSimulationSubsystem::RunMarketVisits` visits each living NPC whose archetype has `TradePolicy.bTrades`, once every `TradeIntervalSimHours` (default 1 sim hour), in its `HomeRegion`'s market, only if that region exists and is open. The whole feature is gated by the server setting `UDASimulationSettings::bNpcTradingEnabled` (Project Settings > Game > DarkAge Simulation), **default false**, and not set in `DefaultGame.ini`.

**One visit** (`FDANpcTrader::Visit`), with no randomness (the same market and NPC always give the same visit):

1. Collect what earlier trades left waiting.
2. Build the goods list: the archetype's fixed `TradePolicy.Goods`, plus, when `bTradeForNeeds` is on, the goods `BuildNeedGoods` works out from the NPC's life (food it eats, inputs for its work recipes, surplus it holds).
3. For each good: read the book's top, fold any new trade into the region's price memory, then decide to sell the surplus above `max(KeepStock, BuyUpTo)` or buy up to `BuyUpTo`, at prices held inside the good's band.
4. Cancel its own resting orders that no longer match (repricing stale orders once), and place what is missing, within `MaxUnitsPerOrder` (default 20), `CoinReserve`, `MaxCoinsPerVisit` and the region's daily caps.

**Prices** ([DANpcTrader.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Private/DANpcTrader.cpp)):

| Function | Rule |
|---|---|
| `ChooseSellPrice(BestBid, BestAsk, BasePrice, MinSellPercent)` | Floor = `max(1, BasePrice x MinSellPercent / 100)`. A bid at or above the floor: sell at the bid. Otherwise rest one coin under the cheapest ask, or at `BasePrice` on an empty book, never under the floor. |
| `ChooseBuyPrice(BestBid, BestAsk, BasePrice, MaxBuyPercent)` | Ceiling = `max(1, BasePrice x MaxBuyPercent / 100)`. An ask at or under the ceiling: buy at the ask. Otherwise rest a bid one coin over the best bid (or at `BasePrice`), capped at the ceiling. |
| `AnchorPrice(Policy, ItemId, RememberedPrice)` | For trading for needs: the remembered price clamped into `[Base x HistoryMinPercent, Base x HistoryMaxPercent]`, or the base price (`PriceHints` entry or `DefaultBasePrice`). |
| Price memory | `FDANpcItemPriceMemory::Smoothed` moves a quarter of the way to each new last-trade price; `SeenTradedQuantity` makes sure the same trade is never counted twice. |
| Crafted goods | Never listed under `inputs' cost at today's prices x CraftProfitPercent / 100` per unit made. |

**Trade policy fields** (`FDANpcTradePolicy` on `UDANpcArchetype`, defaults from the header):

| Field | Default | Meaning |
|---|---|---|
| `bTrades` | false | Takes part in markets. |
| `StartingCoins` | 0 | Coin a new NPC starts with. New money: a one-time faucet. |
| `CoinReserve` | 0 | Coin never spent on buying, so it can still pay listing fees (and is not spent on shop purchases from players). |
| `TradeIntervalSimHours` | 1.0 | Sim hours between visits (min 0.1). |
| `MaxUnitsPerOrder` | 20 | Keeps one NPC from flooding a book. |
| `Goods` | empty | Fixed per-item rules (`FDANpcTradeGood`: `Item`, `KeepStock` 0, `BuyUpTo` 0, `BasePrice` 10, `MinSellPercent` 60, `MaxBuyPercent` 150). |
| `bTradeForNeeds` | false | Also trade for its own life with no list to keep up. |
| `FoodStockSimHours` | 24 | Food to keep, in sim hours of the need it restores. |
| `CraftsToStock` | 2 | Inputs kept for this many crafts of each work recipe. |
| `KeepOtherItems` | 0 | Units of every other item held back (`StartingItems` always kept as its kit). |
| `DefaultBasePrice` | 10 | Worth of an item no hint names. |
| `PriceHints` | empty | Base prices by item for trading for needs. |
| `HistoryMinPercent` / `HistoryMaxPercent` | 50 / 200 | How far recent trades are believed, as a share of the base price. |
| `CraftProfitPercent` | 120 | Lowest sell price for crafted goods, as a share of the inputs' cost. |
| `HungryBuyPercent` | 250 | Highest food price when hungry with nothing to eat. |
| `MaxFoodListed` | 0 (presets use 3) | Most units of one food it eats kept listed; the rest stays in its pack for hungry neighbours. |
| `MaxCoinsPerVisit` | 0 | Most coin one visit may put into buy orders (0 = no cap beyond `CoinReserve`). |

Preset archetypes (`DANpcArchetypePresets`, every faction x role) all trade: `StartingCoins` 300 (smith 600, farmer 80, soldier 150, labourer 60), `CoinReserve` 20, `bTradeForNeeds` true, `MaxFoodListed` 3, fixed goods for roast and salt meat plus each crafter's inputs and outputs, and price hints for farm food (grain 1, turnip 1, cabbage 2, egg 1, goat milk 2, bread 3).

**Regional caps** (`FDANpcMarketLimits`, server config `NpcMarketLimits`; players are never limited by these; 0 = no cap). Counted as committed: placing adds, cancelling gives the remainder back, so repricing never eats the allowance.

| Field | Shipped default (`FDANpcMarketLimits::Defaults()`) |
|---|---|
| `MaxCoinsPerRegionPerDay` | 20000 |
| `MaxUnitsListedPerItemPerDay` | 200 |
| `MaxUnitsBidPerItemPerDay` | 200 |

Day counters and price memory (`FDANpcRegionTradeState`) are not saved: after a restart the day's counters start at zero and prices are learned again from the books, which only makes NPCs more cautious for a day.

---

## Coin conservation

The rule: coin only moves between accounts that already hold it, except at a short list of defined **faucets** (new coin) and **sinks** (coin removed). Every code path that moves coin is all or nothing.

| Moves coin without creating or destroying it | |
|---|---|
| Market escrow, claims, refunds, collects | `FDARegionalMarket` |
| Bank deposits and withdrawals | [Town Bank](Town-Bank) |
| Merchant trades | `ADAMerchant` purse <-> wallet ([NPC Shops and Haggling](NPC-Shops-and-Haggling)) |
| NPC shop trades | NPC purse <-> wallet |
| Hireling wages | wallet -> NPC purse |
| Quest rewards and work orders | the giver NPC's purse (reserved escrow) -> wallet |
| Tavern dice | stake between two purses (`PlayTavernDiceRound`, `MaxWager` 500) |
| Player-funded bounties, target forfeits | escrow and wallets (`EDABountyCoinReason`) |
| Guild treasuries | wallet <-> treasury (`FDAWalletGuildBank`) |
| Enemy loot coin split | `FDAEnemyContribution::SplitCoins` splits a roll among helpers so nothing is lost |

| Faucets (new coin) on master | Amount |
|---|---|
| Starter kit, once per new character | `UDALoopSettings::StarterCoins` = 20 |
| NPC starting purse, once per new NPC | `TradePolicy.StartingCoins` (presets 60..600) |
| Merchant purse income | `FDAMerchantPurseRules::IncomePerWorldHour` = 20 while below `IncomeCap` = 400; `StartingCoins` = 300 on first open |
| Enemy loot coin | `FDALootTable` `MinCoins`..`MaxCoins` per enemy preset |
| Automatic bounty rewards | `EDABountyCoinReason::BountyRewardMinted` ("the one faucet" of the bounty system) |
| Admin `da coin` | developer builds only |

| Sinks (coin removed) on master | |
|---|---|
| Market listing fees | `ListingFeesCollected` per region |
| Market sales tax | `SalesTaxCollected` per region |
| Gear repair | 2 coin per missing durability point (`UDAEquipmentComponent::RequestRepairSlot`) |
| Admin `da takecoin` | GameMaster |
| Guild claims, upkeep and siege declarations | paid out of guild treasuries; see [Guild Territory and Sieges](Guild-Territory-and-Sieges) |

The persistence layer checks market conservation on load: `FDAMarketConservation` recomputes the escrow and claim totals from the saved orders and claims and compares them with the ledger written in the save (`FDAMarketLedger`: `EscrowedCoins`, `EscrowedItems`, `ClaimCoins`, `ClaimItems`). A region that fails stays closed. The fuzz test (`DA.Gameplay.Market.Fuzz.ConservesCoinAndItems`) runs 2000 random places, cancels and collects and checks coin and items are conserved, and `DA.Simulation.Trade.Needs.ThreeDayEconomyConservesCoinAndItems` checks NPC trading over three sim days.

### Economy dashboard

`UDAEconomySubsystem` ([header](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Economy/DAEconomySubsystem.h)) is a server-only world subsystem (Game and PIE worlds) that tracks coin flow for balancing:

- `RecordFaucet(Source, Amount)`, `RecordSink(Source, Amount)`, `RecordWage(Amount)` add to the current window and lifetime totals, per source name (`Other` when none). Non-positive amounts are ignored.
- `CaptureSnapshot()` builds a live `FDAEconomySnapshot` without resetting: total faucets, sinks, wages, `PlayerWalletSupply` (sum of online players' wallets), `BankVaultSupply` (sum of online players' bank reserves), `GuildTreasurySupply` (every guild), `MarketEscrowSupply`, `MarketFeesCollected` (listing fees plus sales tax over all regions), per-source maps and the UTC time. `GetTotalCoinSupply()` = wallets + bank + guilds + escrow; `GetNetFlow()` = faucets - sinks.
- A repeating timer every `LogIntervalSeconds` = 3600 real seconds calls `FlushHourlyLog()`, which logs `[EconomyHourly] Supply=... (wallets=... bank=... guilds=... escrow=...) | Faucets=... Sinks=... Net=... Wages=... MarketFees=... | TopFaucets=[...] | TopSinks=[...]`, keeps the snapshot (up to `MaxStoredSnapshots` = 168, a week of hours) and resets the window.

NPC shop totals are kept separately by `UDAShopSubsystem` (`FDAShopLedger`) and logged every 10 minutes (see [NPC Shops and Haggling](NPC-Shops-and-Haggling)).

---

## Server authority and replication

- Only the server adds or removes coin. `UDAWalletComponent::AddCoins` and `RemoveCoins` are `BlueprintAuthorityOnly`; there is no client entry point. Coin moves through server systems that validate their own requests.
- The wallet's `FDACoinPurse` replicates owner-only (`ReplicatedUsing = OnRep_Purse`): nobody else sees how much coin a player carries. `OnCoinsChanged(NewCoins)` fires on the server and owning client.
- `UDAMarketComponent::CurrentRegionId` replicates owner-only and fires `OnRegionChanged`.
- Market requests carry intent only: region, item ID, side, price, quantity or order ID. The server checks, in order: the request token bucket; that the request names the region the player is standing in (`WrongRegion`) and that region has a market (`UnknownRegion`); that the player's saved record is loaded (`MarketClosed`, `UDAPersistenceSubsystem::IsPlayerReadyToTrade`); that the item ID is typed `DAItem`; then everything again inside `UDAMarketSubsystem` and `FDARegionalMarket` against the catalog and the player's own inventory and wallet.
- Goods move only through `UDAInventoryComponent` and `UDAWalletComponent` server calls.
- Markets are never replicated; the `UDAMarketSubsystem` exists on clients but `GetServer` returns null there and every call returns `NoAuthority`.
- Trade notices strip the other side's trader ID.

---

## Data assets, settings and content

| What | Where |
|---|---|
| Market regions | `UDAMarketRegionDefinition` assets (`DAMarketRegion`) under `/Game/DarkAge`. Validation: fees and tax must be 0..10000 bp, `MinListingFee` >= 0, limits >= 1 (errors); warning if `DisplayName` is empty. |
| Region areas | `ADAMarketRegionVolume` instances with `Region` set. |
| Player request limits | Blueprint defaults on `UDAMarketComponent`. |
| NPC trading on/off and caps | Project Settings > Game > DarkAge Simulation: `bNpcTradingEnabled` (default false), `NpcMarketLimits`. |
| NPC trade behaviour | `TradePolicy` on each `UDANpcArchetype`. |
| Starter coin | Project Settings > Game > DarkAge First Loop: `StarterCoins` (20). |

On master there are **no `DAMarketRegion` assets and no region volumes in content**, so no market is open until they are made in the editor (or registered from code).

---

## Saving

- Each player's purse is saved in their record (`FDAPlayerSaveRecord::Coins`) next to their bag; `UDAWalletComponent::RestoreFromSave` sets it on load. `FDAPersistenceRules::ValidatePlayerRecord` checks the coin is in range.
- Markets are saved in every checkpoint as `FDAMarketSaveRecord` per region: open orders in placement order, waiting claims, per-item trade stats (last price, traded quantity), ID counters, fee totals and the conservation ledger. Books are not written; they are rebuilt on load. Tuning is not saved: it always comes from the region asset, so a designer's change applies to saved markets.
- Orders and claims owned by a non-persistable ID (a `Session_` player) are left out of the save and counted.
- On start, `UDAPersistenceSubsystem` holds every region closed (`HoldTradingUntilLoaded`), imports each saved region (`ImportRegion`, refused for an open or already-traded region), and opens each one that passed. A region that fails its checks stays closed and its saved record is carried and written back unchanged, so no data is lost. Regions in the save that no asset registers are carried too. If the saved world cannot be used at all, markets stay closed and nothing is written.
- NPC records (their purses, inventories and escrowed goods via market orders) are saved in the `DANpcSim` world section. The `bNpcTradingEnabled` setting comment still says to leave NPC trading off until NPC records are saved.

See [Server Persistence](Server-Persistence).

---

## Console and admin commands

Typed as `da <command>` in the `~` console.

| Command | Aliases | Arguments | Role | Does |
|---|---|---|---|---|
| `da market` | `markets` | `[region] [item id]` | Moderator | Read-only. No arguments: every region with open orders, coin escrowed, fees and tax. A region: its first listed items with bid, ask and last price. A region and item: last trade, traded quantity, escrowed units and every ask and bid level. |
| `da economy` | `econ` | `[history\|flush]` | Moderator | The economy dashboard: live snapshot; `history` shows the last 10 hourly snapshots; `flush` logs and resets the window now. |
| `da coin` | `givecoin`, `money` | `<amount> [player]` | Developer, developer builds only | Adds coin to a purse (a faucet). |
| `da takecoin` | | `<amount> [player]` | GameMaster | Removes coin from a purse (refunds, exploit clean-up). |

Amounts are pence (`250`) or `3l4s2d` (quote it if you use spaces).

---

## Tests

| Prefix | File | Covers |
|---|---|---|
| `DA.Gameplay.Market.Coin.PurseRules` | [`DAMarketTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAMarketTests.cpp) | Add/remove/cap fail cleanly. |
| `DA.Gameplay.Market.Escrow.*` | same | `SellHoldsItemsAndFee`, `BuyHoldsCoinAndFee`, `AllOrNothing` |
| `DA.Gameplay.Market.Match.*` | same | `PriceThenTimePriority`, `PartialFillsAndRemainderRests` |
| `DA.Gameplay.Market.Cancel.RefundsEscrow` | same | Cancels return escrow to claims; only the owner can cancel. |
| `DA.Gameplay.Market.Validation.RejectsBadRequests` | same | Unknown item, bad price/quantity/side, invalid trader, self-trade, too many orders. |
| `DA.Gameplay.Market.Fees.ListingFeeAndSalesTax` | same | Fee on the resting part only; tax off seller proceeds. |
| `DA.Gameplay.Market.Collect.LeavesWhatDoesNotFit` | same | Collect moves what fits and keeps the rest. |
| `DA.Gameplay.Market.Fuzz.ConservesCoinAndItems` | same | 2000 random operations conserve coin and items; the book stays consistent. |
| `DA.Gameplay.Persistence.Market.*` | `DAPersistenceTests.cpp` | `ConservedAfterReload`, `RefusesBadData` |
| `DA.Gameplay.Economy.Dashboard.*` | [`DAEconomyDashboardTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DAEconomyDashboardTests.cpp) | `LedgerWindow`, `SubsystemFlush` |
| `DA.Gameplay.Infamy.WalletBank.*` | `DAWalletBountyBankTests.cpp` | Bounty coin through wallets: `GiveAndTake`, `AllOrNothing`, `OfflinePlayersStayOwed` |
| `DA.Simulation.Trade.*` | DASimulation tests | `BakerBuysFarmersFlour`, `PricesStayInsideTheBand`, `RepricesStaleOrdersOnce`, `RespectsCoinReserveAndPoliciesThatAreOff` |
| `DA.Simulation.Trade.Needs.*` | DASimulation tests | `DemandComesFromFoodAndRecipes`, `HungryNpcBuysFood`, `PricesFollowRecentTradesInsideTheBand`, `RegionCapsStopFloodAndDrain`, `SellsSurplusNeverUnderCost`, `ThreeDayEconomyConservesCoinAndItems`, `TradesOnlyInItsOwnRegion` |
| `DA.UI.Market.*`, `DA.UI.Format.*` | DAUI tests | Market screen logic (`Bags.AggregatesStacks`, `Cost.OverflowSafe`, `Draft.ChecksCoinsAndHeldItems`, `Draft.RejectsBadInput`, `Paging.Offsets`, `Text.CoinsAndClaims`), `CoinText`, `ParseCoins` |
| `DA.Admin.Parse.Coins` | DAAdmin tests | Admin coin parsing. |

---

## Known gaps and open work

- **No market regions or volumes in content** on master. Trading needs at least one `DAMarketRegion` asset and a volume around a town.
- **NPC trading is off by default** (`bNpcTradingEnabled = false`). Its comment says to keep it off until NPC records are saved, but the `DANpcSim` world section now saves NPC records; whether it is safe to turn on is worth confirming. NPCs trade only in the market whose region ID equals their `HomeRegion`, while settlement regions use site IDs and markets use region asset names, so these must be made to match.
- **Nothing records faucets or sinks.** `RecordFaucet`, `RecordSink` and `RecordWage` exist but no gameplay code calls them, so the dashboard's flow numbers stay at zero; only the supply lines and market fees are live. `MarketEscrowSupply` is never filled in (always 0), and wallet and bank supply count online players only.
- **Order expiry** (returning escrow to claims after a set time) is not built.
- **Untradeable items** (quest items, bound gear) have no flag.
- **Guild territory taxes** (a region's tax set by the guild holding it and paid to it) are a design idea only.
- An NPC that dies keeps its orders and claims; the TDD says the simulation should cancel them and hand on its claims (inheritance is a design question).
- The CHANGELOG still says the Market screen opens with M; the hotkey on master is **B** (M is the map).

---

## Related pages

- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Town Bank](Town-Bank)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling)
- [Infamy and Bounties](Infamy-and-Bounties)
- [Guild Territory and Sieges](Guild-Territory-and-Sieges)
- [Server Persistence](Server-Persistence)
- [NPC Simulation](NPC-Simulation)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
