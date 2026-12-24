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
- ~~Should players be able to sabotage works (outside sieges), with infamy?~~ Yes, as designer options: see "Sabotage" below.
- `DABuilding` now has a structure record with damage and repair. Public works could move onto it later.

## Sabotage (outside sieges)

Code: `DAPublicWorksSabotage` (pure rules and saved state), `UDAPublicWorksSabotageSubsystem` (server),
`UDAPublicWorksSabotageComponent` (player requests). Settings: Project Settings > Game > DarkAge Public Works Sabotage.
Every choice is a designer option; nothing is a flat chance.

**Kinds** (each can be switched off, limited to some kinds of work, and tuned on its own):

| Kind | What it does | Default works | Crime |
|---|---|---|---|
| Smash | Integrity lost now; a repair round opens like any damage. Loud. | Any | Vandalism |
| Steal materials | Carries off goods or coin already given to an open round; the line asks again. Only what fits in the bags. | Any | Theft |
| Poison | The well stops working for some world days (fouled water) and villagers lose Safety. Needs a poison item (spoiled meat, grey sap, blighted meat), used up. Quiet. | Wells | Poisoning |
| Weaken supports | Hidden: wear and floods hit harder until villagers find it. Never shown on the site. | Bridge, ford, mill, well | Sabotage |
| Jam | Out of action for some world hours (crossing closed, wheel stopped, trench filled). No integrity lost. | Bridge, ford, mill, salt trench | Vandalism |

**Where it is allowed.** Per zone tier: Forbidden (the server refuses), Crime or Lawful, with infamy and standing scales,
extra watch points and an integrity floor (default: heartland is a crime that counts double and can't take a work below
25; borderland a crime; wilds lawful but factions still remember). Per faction land (the region's dominant faction): an
optional access override, scales, patrol watch points, and other factions that care. Members of the guild holding the
work's territory use `OwnerGuildAccess` (default lawful). Fighters of a siege running at the territory use
`ActiveSiegeAccess` (default lawful). A site can be made immune (`bCanBeSabotaged`). A daily harm limit per work.

**How well it goes (craft)** = craft skills (per kind, e.g. Mining and Woodcutting for smashing, Herbalism for poison)
+ the best tool and a shrinking share of each further one (or a bare-handed penalty) + care - darkness - storm, against
hardness = base + material (timber, stone, earthwork, iron, or the kind's usual one) + soundness (integrity) + the site's
offset - weakness already in it, scaled by how much the kind cares about material. A logistic of the margin gives the
effect strength, with a small random spread.

**Who sees (stealth)** = stealth skills + darkness (daylight, moon, village lamps fading with distance) + weather cover
(blended into the weather it is turning into) + distance from homes + quiet care - armour noise, against watch = base +
the place's watch points + guards and soldiers nearby (smooth, each adds less) + people about (sleepers count less) +
the region's alertness (rises after sabotage, halves over world hours) + upkeep (working works are tended, ruins are not;
repair crews on site) + the act's noise masked by rain and storms + exposure from careful (long) work + clumsiness from a
weak craft result + infamy tier + the saboteur's known record. Two logistic midpoints give Unseen / Noticed / Identified.

**After.** Harm (1 = a full-strength smash) drives everything that follows. Standing: the land's faction, the land's
caring factions and the factions that care about that kind of work anywhere (Wellkeepers and wells, Grey Cloister and
Rootwise and salt trenches), by who saw (only a name costs standing unless the designer says suspicion costs too). The
village is shaken (Safety) and grows alert when anyone knows: someone saw, or the result is plain to see. Villagers clear
jams and cleanse poison faster the more of them there are, look for hidden weakening each day (a smooth chance from
villagers, alertness, size and repairs, seeded per work and day), take the cut timbers out when they find it (a repair
round opens) and give more toward a sabotaged work's repair while they are upset. Skills learn from every try.

**The law.** On master there is no way to give infamy for anything but a kill, so sabotage does not give infamy by
itself. Every finished attempt is broadcast (`OnSabotageNative`) with a report: offender, work, region, location, kind,
crime, who saw, whether it was a crime here, harm, suggested infamy (smooth in harm, soft-capped near three attempts) and
the standing applied. Crimes go to `SetCrimeSink`. Where the justice PRs are on the base (68 witness law, 208 jail and
prison, 211 crimes in play), the hook is one call in their wiring:
`UDAInfamySubsystem::RecordCrime(Offender, nullptr, 0, Kind, Report.Harm, Report.Location)`, with `Vandalism`,
`Poisoning` and `Sabotage` added at the end of `EDACrimeKind` (Theft already exists) and severities in the justice rules.
Unseen crimes (option `bReportUnseenCrimes`) suit their pending-crime flow, so rumours and inspection can find them later.

**Saving.** The works section is now version 2 (adds what thieves carried off; version 1 still loads). Conservation is
coin and units in = pledged + used up + carried off. Sabotage keeps its own world section `DAPublicWorksSabotage` v1:
jams, poison, weakness, today's harm, urgency, region alertness and saboteur records.

**Still to do.** UI to choose a kind, care and pile (calling `RequestSabotage`); visuals for `bJammed` and `bPoisoned` on
the site view; the justice wiring above once those PRs land; NPC memories and rumours of a named saboteur (PR 211's
opinion system can listen to `OnSabotageNative`).

## Tests

`DA.Livelihoods.PublicWorks.*`: repair rounds and clamping, proportional rounds after damage, sieges, seasonal wear,
seeded floods, village funding with reserves and conservation, mill/well/trench effects, save round trip and refusals,
presets use real items.

`DA.Livelihoods.PublicWorks.Sabotage.*`: the law by zone, land, owner guild and siege; both contests move smoothly with
every factor (no steps); rolls pick the outcome; harm, infamy and standing; jams, poison, hidden weakening and villager
reactions (seeded); theft with conservation and undo; both save sections; defaults use real items.
