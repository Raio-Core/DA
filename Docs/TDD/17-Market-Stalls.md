# Market Stalls

Status: built, not compiled or tested yet. Every number is a proposal.

Players sell what they craft to each other at stalls in towns. All usable weapons and armour are made by crafters, so
this is where most gear changes hands. The code is in `Source/DALivelihoods` under `Stalls`.

## How it plays

1. Use a stall in a town (E). The Stalls screen opens on that town.
2. **Sell:** pick crafted goods from your bags, set a price for one and a count. The screen shows the fee, the tax and
   what you would get. The fee is paid at once and the goods leave your bags.
3. **Browse:** narrow by town, kind of goods and the skill that makes them; sort by price, newest or ending soon. Goods
   in other towns can be seen but not bought from afar. Gear shows the durability it has left.
4. **Buy:** some or all of a listing. The buyer pays the asking price and gets the goods at once.
5. **Collect:** takings, goods taken down and goods that ran out wait in the town they were listed in. The seller does
   not have to be online for a sale. An online seller is told about it.

Hauling goods to where they sell is the player's job: nothing moves between towns by itself.

## Settings

**Project Settings > Game > DarkAge Economy** (`UDAEconomySettings`):

| Setting | Default | Notes |
|---|---|---|
| Stalls Enabled | on | Off keeps goods and coin safe but shuts the market. |
| Stalls Per Town | 6 | Settlements have no size to read, so towns that differ need a line in Towns. |
| Sellers Per Stall | 4 | Stalls x this = players who can sell in a town at once. |
| Towns | Lower Brant: 24 stalls | Own stall count (0 = no market) and own tax. |
| Max Listings Per Player | 10 | Counts every town. |
| Listing World Hours | 168 | A world week, 42 real hours at 4:1. Runs only while the server is up. |
| Max Quantity, Max Unit Price | 1000, 100,000,000d | |
| Crafted Goods Only | on | Crafted = some recipe makes it. |
| Allow Perishables | on | |
| Min Condition Percent | 0% | Least durability gear must have left to be listed. 0 = anything, 100 = only as new. |
| Listing Fee Percent, Min Listing Fee | 1%, 1d | Not refunded. |
| Listing Fees To Treasury | on | Off = the fee leaves the game (sink `StallFees`). |
| Sales Tax Percent | 5% | Off the seller's takings, into the town's treasury. |
| Use | | Range, page size, seeing other towns, request interval, check interval. |
| Placing | | Self-placing on or off, distance, spacing, slope, stall class and meshes. |

## Stalls in the world

`ADAMarketStall` opens the market of its town. Every stall in a town shows the same goods; the stall itself shows who
sells there. Make a Blueprint child to dress it (`GetKeepers`, `OnKeepersChanged`) and set it as Stall Class.

Place them by hand, or let `UDAStallSubsystem` put up what a town still lacks when a player first comes near. It tries
rings around the settlement's market square (`FDAStallPlanner`) and skips spots that are blocked or too steep. If too few
spots are clear, the town keeps its full number of sellers and they share the stalls that stand.

The default meshes are the Medieval Castle pack's market stalls. Without the pack a plain block is shown.

## Rules

`FDAStallMarket` is plain data with no world, so tests drive it directly.

- Goods are inside the listing while they are up, so nothing can be sold twice.
- Every request is all or nothing.
- Price paid = takings + tax. No coin is made or lost.
- Listing IDs are never reused, so an old screen can't buy something else.
- One seller's goods in a town are all at one stall.
- Gear is sold as worn as it is. A listing holds goods of one item and one amount of wear, and the seller picks which.
  The wear stays with the goods when they are bought, taken down or run out, and in saves, so a stall never mends anything.
- Crafted gear keeps its maker's mark, quality and history the same way ([Maker's Marks](18-Makers-Marks.md)). Each marked copy
  is a listing of its own, named by its `InstanceId` (`RequestPostCopy`), so a buyer knows exactly which one they get. It counts
  towards Max Listings Per Player like any other. A plain listing never takes a marked copy. Buyers see maker, place and
  quality; the history comes with the item.
- Food comes down when it would have gone off, and what is left has spoiled.

## Server and network

`UDAStallComponent` on the player state sends what the player wants: an item, count and price, or a listing and count.
The server finds which stall the player stands at and checks they are alive, near enough, loaded and not asking too fast.
It then answers with a receipt, the player's own listings and the page they were on. Listings are never replicated whole.

## Town treasury

`UDATownSubsystem::GetTreasury()` holds one purse for each settlement (`FDATownTreasury`). Nothing spends it yet. Town
projects (living towns, stage 3) should use `Withdraw`. `da town <region>` shows the balance and how many sellers a town
has. The economy dashboard counts treasuries (`towns=`) and waiting takings (`escrow=`).

## Saving

World sections `DAMarketStalls` (version 3; version 1, from before wear, still loads with its goods as new, and version 2, from
before maker's marks, with its goods unmarked) and `DATownTreasuries`. If the saved market can't be read it is kept as it was and the
market stays shut, so nothing is lost by trading over it. Goods of players with no lasting ID (offline play) are not
saved, like their bags.

## Not the regional market

The order book on B (`08-Regional-Markets.md`) is a separate system: nameless buy and sell orders in market regions. No
region is set up in the world today. Stalls are fixed prices from named sellers.

## Known gaps

- Goods waiting to be collected are shown without their quality. It is there once they are collected.
- Gear listed before version 3 lost its mark when it was put up; that can't be brought back.
- Goods can't be sorted or narrowed by wear or quality.
- Food bought or taken down comes back fresh, because a listing doesn't keep the age of what is in it.
- Bandages and poultices show under Materials until their items are marked as consumable.
- The skill filter reads the recipes and skills in the catalogue. Designer skill overrides (PR #156) are not read.
- NPCs don't buy or sell at stalls yet.
- Changing Stalls Per Town while playing changes who can sell at once, but stalls already standing stay up until restart.

## Tests

`Automation RunTests DA.Livelihoods.Stalls` and `Automation RunTests DA.UI.Stalls`.

To check in a running game: stalls stand in Lower Brant's square and face it; E opens the screen; two players can sell
and buy; `da town Region_LowerBrant` shows the tax; listings are still there after a server restart.
