# Regional Markets

[← Items and Inventory](06-Items-and-Inventory.md) | [TDD Overview](00-Overview.md)

Player-driven markets, one per region, run entirely on the server. Players and NPCs place buy and sell
orders for the same item IDs from [Items and Inventory](06-Items-and-Inventory.md), into the same order
books, under the same rules. Nothing is replicated except what a player asks to see about their own region.

> Numbering: several open branches each add a `07-*.md`. This one is `08` to stay out of their way; renumber
> freely when they merge.

## Pieces

| Type | File | What it is |
|------|------|------------|
| `FDACoinPurse` | `Public/Economy/DACoinPurse.h` | A coin amount (`int64`, capped at 10^15) with add/remove that fail without changing anything. |
| `UDAWalletComponent` | `Public/Economy/DAWalletComponent.h` | Player wrapper on `ADAPlayerState`: server-only changes, owner-only replication. |
| `FDATraderId` | `Public/Market/DAMarketTypes.h` | Who owns an order: kind (Player or Npc) plus a stable key. |
| `FDAMarketAccount` | `Public/Market/DAMarketAccount.h` | Interface for anyone who trades: count/add/remove items, read/add/remove coin. |
| `FDAInventoryMarketAccount` | `Public/Market/DAMarketAccount.h` | An account over a plain `FDAInventory` and `FDACoinPurse`. NPCs and tests use this. |
| `FDARegionalMarket` | `Public/Market/DARegionalMarket.h` | One region's market as plain data: books, escrow, claims, fee totals, and all the rules. |
| `UDAMarketRegionDefinition` | `Public/Market/DAMarketRegionDefinition.h` | Primary data asset (`DAMarketRegion`): display name and per-region fee/tax/limits. |
| `UDAMarketSubsystem` | `Public/Market/DAMarketSubsystem.h` | Server world subsystem holding one `FDARegionalMarket` per region asset. |
| `UDAMarketComponent` | `Public/Market/DAMarketComponent.h` | Player door to the market on `ADAPlayerState`: request RPCs, region check, rate limit, replies. |
| `ADAMarketRegionVolume` | `Public/Market/DAMarketRegionVolume.h` | Trigger volume that puts a player into a region while their pawn is inside it. |

## Why coin is not an item

PR 9's foundation had no currency. Coin is a plain amount next to the inventory rather than an item stack:

- Market sums are large (price x quantity). An `int64` holds them; item stacks are `int32` with `MaxStack` limits.
- Receiving payment can never fail for lack of bag space or weight, so a trade never has to be undone halfway.
- No stack splitting, rounding or overflow edge cases in escrow and refunds.

If physical coin is wanted later (looted purses, minted coins), make an item that converts to and from the purse.

## Regions and IDs

A region's ID is its `DAMarketRegion` asset name (for example `MarketRegion_Heartland`). Put the assets under
`Content/DarkAge/Markets/`; the Asset Manager scans `/Game/DarkAge` (see `Config/DefaultGame.ini`). Do not rename
a shipped region asset, for the same reason as items.

Place an `ADAMarketRegionVolume` around each market town and set its `Region`. A player can only trade in, and
only see data for, the region whose volume they stand in. With no volumes placed, nobody can trade.

## Rules

- **Limit orders only**, good until cancelled. Each has item ID, side, unit price, quantity and owner.
- **Escrow on placement, all or nothing.** A sell order takes the items; a buy order takes `UnitPrice x Quantity`
  coin. The listing fee is charged at the same time. If any part fails, the account is left exactly as it was.
- **Matching** on the server, at placement: price first, then time. An incoming order trades against resting orders
  at the resting order's price, as far as its limit allows. Partial fills are normal; any remainder rests.
  A buyer who gets a better price than their limit is refunded the difference.
- **Self-trade is rejected.** An order that would cross its owner's own resting order fails with `SelfTrade`.
- **Cancels** return the order's remaining escrow, including the unused part of a buy order's coin. The listing
  fee is not refunded.
- **Claims, not direct delivery.** Trades and cancels credit the trader's claims in that region (coin and items).
  The trader collects them into their bags. This means a trade settles even when the other side is offline, has full
  bags, or is an NPC that is not loaded. Collecting moves as much as fits and leaves the rest waiting.
- **Fees and tax** come from the region asset's tuning, in basis points (100 = 1%):
  - Listing fee: charged only on the part of an order that rests on the book (`MinListingFee` applies). Default 1%.
  - Sales tax: taken from the seller's proceeds, rounded down. Default 2%.
  - Both leave the economy as a coin sink. Totals are tracked per region for reporting.
- **Limits:** price up to 10^9, quantity up to 10^6, and `MaxOrdersPerTrader` open orders per region (default 50).
  Region tuning can lower the caps but never raise them past the hard limits, so sums cannot overflow.

## Authority and visibility

- Clients call `RequestPlaceOrder`, `RequestCancelOrder`, `RequestCollect`, `RequestItemSummary`, `RequestListings`
  and `RequestMyOrders`. Each sends a Server RPC carrying intent only: region, item ID, side, price, quantity or
  order ID. No client value creates or moves goods.
- The server checks, in order: request rate (token bucket, 4 per second, burst 10), that the player stands in that
  region, that the item ID is a `DAItem`, then everything again in `FDARegionalMarket` against the catalog and the
  player's own inventory and wallet.
- Goods move only through `UDAInventoryComponent` and `UDAWalletComponent` server calls, so their replication and
  change events fire as usual.
- Players receive summaries on request, for their current region only: the top price levels for one item, a paged
  list of items with best bid and ask, and their own orders and claims. Books are never replicated whole and never
  name other traders. Trade notices strip the other side's ID.
- `CurrentRegionId` and the wallet replicate `COND_OwnerOnly`.
- Claims are collected automatically on entering a region, after placing or cancelling, and when one of the
  player's orders trades while they are in that region.

## NPCs

NPCs trade through the same code with no actor. The simulation holds an `FDAInventory` and an `FDACoinPurse` per
NPC, wraps them in an `FDAInventoryMarketAccount` with an `FDATraderId::Npc(Key)`, and calls:

```cpp
UDAMarketSubsystem* Markets = UDAMarketSubsystem::GetServer(WorldContext);
FDAInventoryMarketAccount Account(FDATraderId::Npc(NpcKey), NpcInventory, NpcPurse, *Catalog);
Markets->PlaceOrder(RegionId, Account, Request);   // escrow, match, rest
Markets->CancelOrder(RegionId, Account.GetTraderId(), OrderId);
Markets->Collect(RegionId, Account);               // proceeds and goods into the NPC's bags
```

Or call `FDARegionalMarket` directly with any `FDAItemCatalog`. `OnTradeExecuted` (native, server) fires for every
trade, so the simulation can react to sales, feed rumour about prices, or track supply.

The NPC key must be stable for as long as its orders and claims exist. When an NPC dies permanently, the
simulation should cancel its orders and collect or hand on its claims (inheritance is a design question).

## Trader IDs

Players are keyed by their online unique net ID string, which is stable across sessions. Offline standalone play
has no net ID, so it falls back to `Session_<PlayerId>`, which is not stable. That fallback is fine for PIE and tests,
not for a live server.

## Tests

`Source/DAGameplay/Private/Tests/DAMarketTests.cpp`, under `DA.Gameplay.Market`. They need no world.

| Test | Checks |
|------|--------|
| `Coin.PurseRules` | Add/remove/cap fail cleanly. |
| `Escrow.SellHoldsItemsAndFee`, `Escrow.BuyHoldsCoinAndFee` | Placement takes exactly the goods and fee. |
| `Escrow.AllOrNothing` | A failed placement changes nothing. |
| `Match.PriceThenTimePriority` | Best price first, then earliest. |
| `Match.PartialFillsAndRemainderRests` | Partial fills, buyer refund, remainder rests. |
| `Cancel.RefundsEscrow` | Cancels return the remaining escrow to claims; only the owner can cancel. |
| `Validation.RejectsBadRequests` | Unknown item, bad price, quantity or side, invalid trader, self-trade, too many orders. |
| `Fees.ListingFeeAndSalesTax` | Fee on the resting part only; tax off seller proceeds. |
| `Collect.LeavesWhatDoesNotFit` | Collect moves what fits and keeps the rest. |
| `Fuzz.ConservesCoinAndItems` | 2000 random places/cancels/collects: coin and items are conserved and the book stays consistent. |

Run them like the inventory tests:

```
UnrealEditor-Cmd.exe "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.Market;Quit" -unattended -nopause -nullrhi -nosound -stdout
```

## Follow-ups

- **Persistence.** Orders, books, claims and purses are `SaveGame` properties and `FDARegionalMarket::RebuildIndexes`
  restores the lookup index after loading, but nothing saves or loads them yet. Escrowed goods live only in the
  market, so a server restart today loses them. This must land with the persistence layer, before any public test.
- **Order expiry**, returning escrow to claims after a set time.
- **Untradeable items** (quest items, bound gear): a flag on `UDAItemDefinition` checked at placement.
- **Guild territory taxes:** a region's tax could be set by the guild holding it, with the take paid to the guild
  instead of leaving the economy.
- **Moving goods between regions** is deliberately not possible through the market. Hauling is gameplay.
- **Market UI**, bound to the component's events.
