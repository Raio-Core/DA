# 28 — Fair economy and self-checking audits

Status: code complete, unbuilt (no Unreal build in the cloud). Pure logic tested with a stand-in build; run `DA.` locally.

## Why

DarkAge is multiplayer. If one player can buy or sell at a better price than another at the same place and moment,
players team up and buy through whoever gets the best price, and the economy stops being one economy. And an economy
this size (players, NPC simulation, regional markets, stalls, guilds, bounties, caravans) will have bugs that make or
lose coin. So:

1. **One price for everyone.** At one market, shop or stall at one moment, every trader sees the same numbers. Prices
   still move with real supply and demand, region, time and item quality, equally for all.
2. **The economy checks itself, and its parts check each other.** Every coin that moves is booked twice; audits check
   the books balance, that every flow is named, and that every vault holds what the books say. A trade watch scores
   collusion. Findings become flags for people. Nothing bans or reverses anything on its own.
3. **Stabilisers lean on the whole market**, never on one trader: fees against inflation, caravans across regions.

## Per-player differences found on master (73c8a00 / ceb524d) and what changed

| Where | What differed | Driven by | Now |
|---|---|---|---|
| NPC shops, `FDAShopLogic::UnitSellPrice` | `FriendDiscountPercent` (10%) off the asking price | NPC memory: the customer helped them (`WasHelpedBy`) | Removed. Friends roll haggles with advantage (unchanged) and see "They remember your kindness". |
| NPC shops, `FDAHaggleBook` / `QuotePlayerBuys/Sells` | A won haggle took 8% (15% crit) off buying and added 6% (12%) to selling, per customer per shop | Haggling skill + d20 | Removed. A won haggle now gives **market information** (`FDAShopIntel`), deeper with a wider margin: depth 1 the shop's reference price and whether it follows the market; 2 also how many units before scarcity raises the price and how much the offer drops per unit; 3 (margin ≥ 10 or natural 20) also the best bid/ask for the item in other regions and where. Skill, friendship (advantage) and the roll all feed it. |
| NPC shops, `UDARenownSubsystem::GetShopPercent` in `BuyPercent/SellPercent` | Renown discount up to 15%, surcharge up to 25% | Faction standing | No longer applied to prices. Hostile standing still refuses trade (`IsRefusedTrade`). `FDARenownLogic::ShopPercent` is left in place (open PR 228 edits it) but nothing prices with it. |
| Hirelings, `FDAHireLogic::AskingDailyWage` | `HelpedDiscount` (10%) off the daily wage | NPC memory of being helped | Removed; the setting is kept (now 0, under Deprecated) so configs load. A grudge still refuses. |
| `FDAFableRenownAndCraftLogic::ComputeMerchantPriceMultiplier` | Hero up to 10% off, villain up to 15% on | Morality | Returns 1. It had no live caller, but anything wiring it later gets one price. |

Checked and already the same for everyone: regional market order books and fees (per region), market stalls (the
seller's asking price, per-town tax), merchants (`FDAMerchantLogic`, per line), quest rewards (per quest), bounty
payouts (per bounty), crafted item quality pricing (per item). Not price advantages and left alone: the jail bribe
(odds of acceptance, uses Haggling), pickpocketing and prison gambling (skill contests), production yields from skill.

## The double-entry journal (`FDAEconomyJournal`)

Every coin (and, for trades, every item) that moves is posted at least twice under one **reason**: where it left and
where it arrived. Holders are classes of account (`DAEconomyHolders`): `PlayerWallets`, `PlayerBanks`, `PlayerBags`,
`NpcPurses`, `NpcStores`, `MarketBooks`, `StallBooks`, `TownTreasuries`, `GuildTreasuries`, `BountyPots`,
`PublicWorks`, `QuestEscrow`, `Caravans`, and `World` (outside the economy: posting from World makes, posting to World
destroys).

Each reason is registered as a Transfer (must sum to zero, never touches World), Faucet (may make), Sink (may destroy)
or FaucetOrSink (an admin's hand, the tavern's house). `Unspecified` is deliberately not registered.

Wallets post every change themselves under the reason in force, set with one line where a flow starts:

```cpp
FDAEconomyReasonScope Why(DAEconomyReasons::ShopTrade);
```

and the caller posts the other side (the NPC's purse, the books, World). All 24 wallet call sites on master are named:

| Reason | Kind | Sides |
|---|---|---|
| ShopTrade, MerchantTrade, HireWage, Tavern, Theft | Transfer | wallet / NPC purse (shops also goods: bag / NPC stores) |
| Bank | Transfer | wallet / player bank |
| Market | Transfer | account / market books (NPC and caravan accounts posted by the market subsystem) |
| MarketFees, StallFees | Sink | books / World |
| Stall | Transfer | wallet / stall books / town treasuries |
| Guild | Transfer | wallet / guild treasuries |
| Territory | FaucetOrSink | guild treasuries / World (claims, sieges, upkeep, refunds) |
| TerritoryTax | Transfer | town treasuries / guild treasuries |
| QuestEscrow, QuestReward, QuestPenalty | Transfer | NPC purse / quest escrow / wallet |
| QuestForfeit | Sink | quest escrow / World (giver died) |
| PublicWorks, Sabotage | Transfer | wallet / public works fund |
| BountyEscrow, BountyForfeit | Transfer | wallet / bounty pots |
| BountyMinted, PrisonWinnings, CreatureLoot, LoopReward (starter coin), CaravanSeed | Faucet | World / holder |
| JusticeSink (fines, wagers, gear fees, bribes), RenownAmends, PlotClaim, PlotUpkeep | Sink | holder / World |
| Admin | FaucetOrSink | wallet or treasury / World |

## Audits (`FDAEconomyAuditor`, every `AuditIntervalSeconds`, default 60 s)

1. **Journal**: per reason and asset, postings must sum to zero (`UnbalancedReason`); unregistered reasons
   (`UnnamedFlow`); transfers touching World, faucets destroying, sinks making.
2. **Vaults against books** (`HolderMismatch`): for every holder measured in full (market books = escrow + claims in
   every region; stall books; town treasuries; guild treasuries; the caravan purse), what it holds now minus what it
   held at the last rebase must equal the journal's balance for it. A bug in the code that moves coin, or in the code
   that holds it, shows here. Player wallets and banks are not reconciled, because offline players' purses aren't
   loaded; they are covered by the journal balance instead.
3. **Market invariants**: each region's `FDARegionalMarket::CheckInvariants` (books, index, escrow agree).
4. **Trade watch** (below).

Every check is a smooth curve: severity = 1 − e^(−size/scale), with the scale growing with the volume or holdings
involved. Findings feed **flags**: each flag's score is smoothed over audits (`Smoothing`), opens at `OpenLevel` and
closes below `CloseLevel`, so a single odd moment never raises an alarm and a lasting problem always does. Flags are
logged (`[EconomyWatch] flag opened`), broadcast (`OnFlagOpened`) for admin tools, saved, and can be marked seen.

## Trade watch (`FDATradeWatch`)

Fed every regional market fill and every stall sale. It keeps its own **fair price** per market: volume-weighted, but
one trade can move it at most `FairPriceMaxStep` (8%), so rigged trades can't redefine "fair". Everything decays with
`HalfLifeSeconds` (6 h). Each score is `1 / (1 + e^−(Steepness·(Σ weight·feature − Midpoint)))`:

- **Off-market pair**: how far off fair (volume-weighted), value moved beyond fair, how often, how one-sided, and how
  alt-like either side is (low play hours).
- **Wash trading**: the same item going both ways between the same two, and how often.
- **Funnelling**: value one account received beyond fair, from how many givers, and how much of it from alt-like ones.
- **Price manipulation**: one trader's share of a market's volume, and how hard they push its price: paying off fair,
  or having moved the fair price itself a long way. Thin markets (`MinMarketVolume`) aren't judged.

A one-off favour between friends scores low; a pattern scores high. Nothing is blocked.

## Stabilisers (`FDAMarketStabiliser`, every `StabiliserIntervalSeconds`, default 300 s)

- **Fee controller**: the journal's net coin made minus destroyed per real day, over the coin supply, against
  `TargetDailyGrowth`. Above target, every region's listing fee and sales tax scale up; below, down. At most
  `MaxStepPerAdjustment` per round, inside `MinFeeScale..MaxFeeScale`. One scale for every region and every trader.
- **Caravans**: the caravan guild (an NPC trader, its own journal holder) buys where an item's ask is low and carries it
  to a region whose bid is high, when the gap clears haulage and `MinMarginShare` (25% by default, on purpose: caravans
  take only gaps players have left alone). It never leaves a buy order resting, never sells below cost plus haul, takes
  `TravelSeconds` on the road (goods on the road can't be bought), one trip per item per round, at most
  `MaxTripsOnRoad`. Seeded once with `SeedCoins` (a named faucet).

## Saving

World section `DAEconomyWatch` v1 (`DAEconomyWatchPersistence`): the economy clock, journal balances, the audit
baseline, flags, trade-watch pairs and fair prices, the fee scale and the caravan guild. Saved in the same checkpoint
as markets, stalls, towns and guilds, so reconciliation carries on across a restart. Damaged data is refused whole.

## Admin

Server console (not in shipping builds): `DA.Economy.Audit`, `DA.Economy.Flags` (with keys), `DA.Economy.Ack <key>`,
`DA.Economy.Rebase` (after fixing what a HolderMismatch found), `DA.Economy.Stabilise`.

## Settings

Project Settings > Game > **DarkAge Fair Economy**: `bWatchEnabled`, intervals, and every weight, scale and threshold
of the audit, trade watch and stabilisers.

## Known limits

- Items are journalled for shop and market trades only. Gathering, crafting, loot and use don't post item legs yet, so
  item conservation is checked for trades, not end to end. Coin is end to end.
- The fee controller reads coin supply from the hourly snapshot, which counts online wallets only.
- Market orders owned by session-only IDs aren't saved (by design); after a restart that shows as a MarketBooks
  mismatch, which is true: that coin is gone.
- All weights are first guesses. Tune them on real play with `DA.Economy.Flags` before trusting any flag.

## Tests

`DA.Gameplay.Economy.Fair.*` (journal, reconciliation, flags, trade watch, stabilisers, save/load),
`DA.Livelihoods.Shop.OnePriceForEveryone`, `DA.Livelihoods.Shop.HaggleTellsNotCheapens`, updated
`DA.Livelihoods.Shop.HaggleBook`, `DA.Livelihoods.Hire.*` and `DA.Gameplay.World.FableRenownAndTitles`.
