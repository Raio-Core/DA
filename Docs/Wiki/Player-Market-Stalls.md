# Player Market Stalls

Players sell what they craft to each other at **market stalls** in towns. All usable weapons and armour are made by crafters, so stalls are where most gear changes hands. A seller picks goods from their bags, sets a price and leaves them up; buyers browse and pay the asking price. The town takes a small listing fee and a sales tax into its own treasury.

Stalls were added in #160. #163 made worn gear keep its wear while it is listed. Both were built and passed their tests, but stalls haven't been tried with two players in a running game yet. The code is in the `DALivelihoods` module under `Stalls/`, with the screen in `DAUI`. Every number below is a proposal until playtests.

Stalls are not the regional order book (see [Regional Markets and Coin](Regional-Markets-and-Coin)). The order book is nameless buy and sell orders by region. Stalls are fixed prices from named sellers in one town.

---

## How it plays

1. **Use a stall.** Walk up to a stall in a town and press E. The Stalls screen opens on that town. Every stall in a town shows the same goods; the stall itself shows who sells there.
2. **Sell.** Pick crafted goods from your bags, set a price for one and a count. The screen shows the listing fee, the tax and what you would get. The fee is paid at once and the goods leave your bags. New and worn copies of an item are separate rows, so you choose exactly which copy goes up.
3. **Browse.** Narrow by town, by kind of goods (weapons, armour, tools, food, remedies, materials, other) and by the skill that makes them. Sort by cheapest, dearest, newest or ending soon. Goods in other towns can be seen but not bought from afar. Gear shows its durability, for example "durability 40 / 180".
4. **Buy.** Buy some or all of a listing. You pay the asking price and get the goods at once, exactly as worn as they were listed.
5. **Collect.** Takings, goods you took down and goods that ran out wait in the town they were listed in. You don't have to be online for a sale; if you are, you are told. Come back to that town to collect.
6. **Haul.** Nothing moves between towns by itself. Carrying goods to where they sell is the player's job.

---

## Rules and numbers

### Stall rules

All in `FDAStallRules` ([`DAStallTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Stalls/DAStallTypes.h)). Coin amounts are in pence (d).

| Field | Default | Meaning |
| --- | --- | --- |
| `StallsPerTown` | 6 | Stalls in a town with no line of its own in `Towns` |
| `SellersPerStall` | 4 | Players who can share one stall. Stalls x this = sellers a town can hold at once |
| `Towns` | Lower Brant: 24 stalls (set in `Config/DefaultGame.ini`) | Per-town stall count (0 = no market) and tax (below 0 = use the default) |
| `MaxListingsPerPlayer` | 10 | Counts every town |
| `ListingWorldHours` | 168 | A world week; 42 real hours at the 4:1 clock. Counts down only while the server runs |
| `MaxQuantity` | 1000 | Most of one item in one listing |
| `MaxUnitPrice` | 100,000,000 | Highest price for one item, in pence |
| `bCraftedGoodsOnly` | on | Only things some recipe makes can be sold |
| `bAllowPerishables` | on | Food may be sold; it comes down when it would have gone off |
| `MinConditionPercent` | 0 | Least durability gear needs to be listed. 0 = anything, broken gear included; 100 = only as new |
| `ListingFeePercent` | 1 | Paid up front on the full value. Not refunded |
| `MinListingFee` | 1 | Smallest fee, in pence |
| `SalesTaxPercent` | 5 | Taken from the seller's takings on each sale |
| `bListingFeesToTreasury` | on | Off = the fee leaves the game as a coin sink (`StallFees`) |

There are hard caps over the settings too: `HardMaxUnitPrice` = 1,000,000,000 and `HardMaxQuantity` = 1,000,000, so price times count never passes a purse's cap.

### Use and placing

In `UDAEconomySettings` ([`DAEconomySettings.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Stalls/DAEconomySettings.h)):

| Setting | Default | Meaning |
| --- | --- | --- |
| `bStallsEnabled` | on | Off = no buying, selling or listing. Goods and coin already there are kept |
| `StallRangeCm` | 600 | How close to a stall a player must be to trade, measured by the server |
| `PageSize` | 12 | Rows in one page of a search |
| `RequestInterval` | 0.2 s | Shortest time between two requests from one player |
| `bBrowseOtherTowns` | on | A stall also shows goods for sale in other towns |
| `CheckRealSeconds` | 10 | Real seconds between checks for listings that ran out and towns still missing stalls |
| `bPlaceStallsInTowns` | on | Towns put up their own stalls around the market square |
| `PlaceWithinCm` | 25000 | A town's stalls go up when a player first comes this near |
| `StallSpacingCm` | 450 | Room each stall is given along the row |
| `MaxStallSlopeCm` | 60 | Most the ground may rise or fall under a stall |
| `StallClass` | empty | Stall actor to put up; empty = the plain C++ `ADAMarketStall` |
| `StallMeshes` | Medieval Castle pack `sm_wood_market_A` and `_B` | Looks, used in turn. Missing ones are skipped; with none a plain block shows |

### Market rules

`FDAStallMarket` holds the rules as plain data with no world, so tests drive it directly.

- Goods sit inside the listing while it is up, so nothing can be sold twice.
- Every request is all or nothing. Anything but `Ok` changed nothing.
- Price paid = seller's takings + tax. No coin is made or lost in a sale.
- Listing IDs are never reused, so an old screen can't buy the wrong thing.
- All of one seller's goods in a town are at one stall.
- A listing holds one item at one amount of wear. The wear stays with the goods when they are bought, taken down or run out, and in saves, so a stall never mends anything.
- Players can't buy from themselves.
- Food comes down when it would have gone off, and what is left has spoiled.

A request can fail with any `EDAStallResult`: `Closed`, `NotAtStall`, `UnknownItem`, `NotCrafted`, `PerishableRefused`, `TooWorn`, `BadPrice`, `BadQuantity`, `NotEnoughItems`, `CannotAfford`, `TooManyListings`, `NoStallFree`, `UnknownListing`, `NotThatMany`, `OwnListing`, `NotYours`, `WrongTown`, `NoRoom`, `NothingToCollect` or `TooFrequent`.

---

## How it works

| Piece | File | Job |
| --- | --- | --- |
| `FDAStallMarket` | [`DAStallMarket.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Stalls/DAStallMarket.h) | Listings, waiting goods and coin; post, buy, cancel, collect, expiry, search, save |
| `FDAStallListing`, `FDAStallRow`, `FDAStallQuery`, `FDAStallPage`, `FDAStallOwnerView`, `FDAStallReceipt` | [`DAStallTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Stalls/DAStallTypes.h) | Server-only listing, and what players see of it |
| `UDAStallSubsystem` | [`DAStallSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Stalls/DAStallSubsystem.h) | Owns the market in the world, registers stalls, runs checks, puts up stalls, saves |
| `ADAMarketStall` | [`DAMarketStall.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Stalls/DAMarketStall.h) | The stall in the world. Opens its town's market and shows its keepers |
| `UDAStallComponent` | [`DAStallComponent.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Stalls/DAStallComponent.h) | On the player state. Sends requests and gets answers |
| `UDAUIStallPanel`, `DAUIStallLogic` | [`DAUIStallPanel.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIStallPanel.h) | The Stalls screen, its quote and wording |
| `FDATownTreasury` | [`DATownTreasury.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownTreasury.h) | One purse per settlement, kept by `UDATownSubsystem` |

**Stalls in the world.** Place `ADAMarketStall` by hand, or let `UDAStallSubsystem` put up what a town still lacks when a player first comes within `PlaceWithinCm`. It tries rings around the settlement's market square (`PlanSpots`) and skips spots that are blocked or too steep. Stalls placed by hand count first. If too few spots are clear, the town keeps its full number of sellers and they share the stalls that stand. To dress a stall, make a Blueprint child (`GetKeepers`, `OnKeepersChanged`) and set it as `StallClass`.

**Town treasury.** Listing fees (when `bListingFeesToTreasury` is on) and sales tax go into the town's purse in `FDATownTreasury` (`Deposit`, `Withdraw`). Guilds that hold the land a town stands on tax it out of this purse through `FDATownTaxSource` (see [Guild Territory and Sieges](Guild-Territory-and-Sieges)). The economy summary counts town purses as `towns=` and waiting takings as `escrow=`.

---

## Server authority and replication

- `UDAStallComponent` sends only what the player wants: `Server_Post` (item, count, price, wear), `Server_Buy` and `Server_Cancel` (listing and count), `Server_Browse` (a query) and `Server_Collect`.
- The server works out which stall the player stands at and checks they are alive, within `StallRangeCm`, loaded and not asking faster than `RequestInterval`.
- The server takes goods and coin out of the player's own bags and purse through their components, so clients see the change in the normal way.
- The answer comes back as `Client_Receipt` plus `Client_Data` with the page the player was on and their own listings. Listings are never replicated whole.
- `ADAMarketStall` replicates only its stall number and keepers' names.

---

## Data assets, settings and content

- **Project Settings > Game > DarkAge Economy** (`UDAEconomySettings`): everything in the tables above. The server reads them as it goes, so editor changes apply at once.
- The Lower Brant line (24 stalls) is in `Config/DefaultGame.ini` under `Stalls=(Towns=...)`.
- Default stall meshes come from the Medieval Castle pack. Without the pack a plain block is shown.

---

## Saving

| Section | Version | Holds |
| --- | --- | --- |
| `DAMarketStalls` | 2 | Listings and waiting goods. Version 1 (from before wear) still loads, with its goods as new |
| `DATownTreasuries` | 1 | Each town's purse |

Both are world sections (see [Server Persistence](Server-Persistence)). If the saved market can't be read, it is kept as it was and the market stays shut, so nothing is lost by trading over it. Goods of players with no lasting ID (offline play) are not saved, like their bags.

---

## Console and admin commands

| Command | Role | Does |
| --- | --- | --- |
| `da town <region>` | Moderator | One settlement in full, including its treasury and market (sellers and tax). Example: `da town Region_LowerBrant` |

---

## Tests

Run `Automation RunTests DA.Livelihoods.Stalls` and `Automation RunTests DA.UI.Stalls`.

| Test | Checks |
| --- | --- |
| `DA.Livelihoods.Stalls.Post` | Listing goods, fee, limits on what can go up |
| `DA.Livelihoods.Stalls.BuyPaysTaxToTown` | A sale pays the seller and the town's tax |
| `DA.Livelihoods.Stalls.Limits` | Listing caps, stall room, prices and counts |
| `DA.Livelihoods.Stalls.ExpiryAndPartialCollect` | Listings running out; collecting when bags are nearly full |
| `DA.Livelihoods.Stalls.Browse` | Filters, sorting and pages |
| `DA.Livelihoods.Stalls.SaveRoundTrip` | Save and load; cut or unknown saves are refused |
| `DA.Livelihoods.Stalls.WornGearStaysWorn` | Wear survives listing, buying, taking down and saving |
| `DA.Livelihoods.Stalls.ReadsSavesFromBeforeWear` | Version 1 saves still load |
| `DA.Livelihoods.Stalls.Treasury` | Town purses and their save |
| `DA.Livelihoods.Stalls.Planner` | Stall spots around a square |
| `DA.UI.Stalls.Quote`, `DA.UI.Stalls.Typing`, `DA.UI.Stalls.Words` | The screen's fee and tax quote, price typing and wording |

---

## Known gaps and open work

- **Known bug (found in #221): crafted gear listed at a stall loses its maker's mark and quality, even if the seller takes it back.** Maker's marks (`FDAItemProvenance`, which holds the maker's name and `Quality`) came in after stalls. The stall market moves goods with `RemoveWornItem` and `AddWornItem`, and `FDAStallListing` has no field for marks, so the mark is dropped when goods go up. The regional order book's `FDAMarketClaimItem` already carries `Marks`; stalls need the same. This needs its own fix before players use stalls.
- Goods can't be sorted or narrowed by wear.
- Food bought or taken down comes back fresh, because a listing doesn't keep the age of what is in it.
- Bandages and poultices show under Materials until their items are marked as consumable.
- The skill filter reads the recipes and skills in the catalogue. Designer skill overrides are not read.
- NPCs don't buy or sell at stalls yet.
- Changing stalls per town while playing changes who can sell at once, but stalls already standing stay up until restart.
- To check on the PC in a running game: stalls stand in Lower Brant's square and face it; E opens the screen; two players can sell and buy; a shield worn down by blocking keeps its wear when listed and taken back; `da town Region_LowerBrant` shows the tax; listings are still there after a server restart.

Sources: [`Docs/TDD/17-Market-Stalls.md`](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/17-Market-Stalls.md), #160, #163, #221.

---

## Related pages

- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [Gathering, Crafting and Quality](Gathering-Crafting-and-Quality)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [NPC Shops and Haggling](NPC-Shops-and-Haggling)
- [Living Towns](Living-Towns)
- [Guild Territory and Sieges](Guild-Territory-and-Sieges)
- [Server Persistence](Server-Persistence)
