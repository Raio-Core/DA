# Public works: bridges, fords, mills, wells and salt trenches

Status: code and tests in `DALivelihoods/PublicWorks`; not yet placed in Lvl_SunderedReach.

## What it is

Shared works that belong to nobody. Anyone (a player, a guild through its members, or the villagers of the region)
can give materials and coin toward a repair. Wear, floods, raids and sieges damage them. While a work stands it helps
its region:

| Kind | Standing (Working or Damaged) | Broken or Repairing |
|---|---|---|
| Bridge, Ford | Crossing open | `CrossingBlocker` blocks pawns (and dynamic navmesh) |
| Watermill | Households in the region turn grain into bread (3 grain to 3 bread, up to 10 batches a world day, keeping 6 grain). More bread in stock makes NPC shop bread cheaper through the shops' own scarcity pricing. Optional `PriceEffects` for other pricing code | Nothing |
| Well | Clean water | Region's water is fouled: villagers lose Safety need each world day (`IsWaterFouled`) |
| Salt trench | `IsRootrotHeldBack(Region)` is true | Nothing |

Damaged works run at `DamagedEffectScale` (half) for scaled effects; on/off effects stay on.

## Rules (FDAPublicWorks, plain data, no actors)

- **Integrity** 0 to 100. Broken below 25, Damaged below 60, else Working. Broken with anything pledged = Repairing.
- **Repair rounds.** A round opens once 10 or more integrity is missing. Each line asks for the missing share of the
  work's repair bill, rounded up, at least 1. Lines only grow if the work takes more damage; they never shrink.
  Gifts are clamped to what a line still needs. When every line and the coin are covered, the work goes back to 100
  and what was given is used up (an economy sink). A broken work never comes back part way.
- **Wear** per world day, scaled by season (winter 1.5x, summer 0.75x).
- **Floods** per world day: `FloodChancePerWorldDay` x season (spring 1, summer 0.25, autumn 0.6, winter 0.3) x
  weather (rain 1.5, storm 3). Rolled with `FDASimRandom` seeded from the work ID and day, so a replay floods the same.
- **Sieges.** When attackers win a siege, every work whose `TerritoryId` is that territory loses 40.
- **Villages.** Each world day, villagers of the work's `RegionId` give up to 25 coin (never below a 50 coin
  reserve each) and up to 4 units of bill goods toward an open round. Shown on the honour board as the village.
- **Catch-up** is capped at 30 world days.
- **Honour boards:** top 16 givers and top 8 guilds by share of a full repair (100 points = one whole repair).

## Coin and items

Server only. A request carries intent (site, item, count or coin). The server checks the feature and saving state,
that the player's own save is loaded and kept (while saving runs), and reach. It asks the ledger how much is still
needed, takes exactly that from the bag or purse, then gives it to the work, undoing the take if the work refuses.
Villages work the same way on NPC records. `CheckConservation` proves coin and units in = still pledged + used up;
saves that do not add up are refused whole.

## Saving

World section `DAPublicWorks` v1 (`DAPublicWorksPersistence`): integrity, open round, honour boards, wear clock and
the totals. Definitions come from the placed sites each start. A saved work with no site is kept and written back.

## Placing works (editor, still to do)

1. Place `ADAPublicWorkSite` (or a Blueprint child with ruined and standing meshes driven by `On Condition Changed`).
2. Set a unique `WorkId` (`Coldford_Bridge`), `Kind`, `RegionId` (same name as the NPC home region), and `TerritoryId`
   if it stands in a claimable territory. Leave the bill empty for the kind's preset, or point at a
   `UDAPublicWorkDefinition` asset to share tuning.
3. For bridges and fords, size `CrossingBlocker` across the gap.
4. Suggested first set: one broken bridge on a trade road, a silted mill and a fouled well in a starving village, a
   salt trench on the Rootrot edge.

TODO: a contribution window in `DAUI` (the repair board from `FDAPublicWorkView`, item picker, coin field) calling
`UDAPublicWorksComponent`; admin commands (`da works`, `da setwork`); hooking `IsRootrotHeldBack` into Rootrot spawns
and `GetPriceMultiplier` into shop or market pricing.

## Open questions

- Guild treasuries can't give directly yet; members give in person and the guild is credited. Direct treasury gifts
  need a small treasury hook in `DAGameplay`.
- Should players be able to sabotage works (outside sieges), with infamy?
- `DABuilding` now has a structure record with damage and repair. Public works could move onto it later.

## Tests

`DA.Livelihoods.PublicWorks.*`: repair rounds and clamping, proportional rounds after damage, sieges, seasonal wear,
seeded floods, village funding with reserves and conservation, mill/well/trench effects, save round trip and refusals,
presets use real items.
