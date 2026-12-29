# 28 — Village plight

Settlements really decline. Famine, sickness, Rootrot blight, works falling apart, raiders, beasts and lost hands push a
village below healthy; it asks passing players for help, and it recovers or worsens on its own if nobody answers. What a
player does about it (helps, half-helps, walks past, takes the plea and drops it, or sells to the village at a gouging
price) becomes standing with that village and its faction, NPC memories, and gossip that reaches other villages later and
weaker the further away they are.

**Standing never changes a price.** Every player pays the same at the same market and moment. Standing changes who will
trade with a player at all, which pleas they are trusted with, what NPCs say to them and what is said about them.

Code: `DALivelihoods/Plight` (`DAPlightTypes.h`, `DAPlight.h`, `DAPlightPersistence.h`, `DAVillagePlightSubsystem.h`,
`DAPlightSettings.h`). Quest boards: `IDAQuestOfferSource` (`DAQuests/DAQuestOfferSource.h`). Tuning: Project Settings >
Game > DarkAge Village Plight. Tests: `DA.Livelihoods.Plight.*`, `DA.Simulation.WorldYear.*`.

## Design rule

No static percentages. Every rule is an `FDAPlightCurve` (input range to output range, with an ease: linear, ease in, ease
out, smooth, smoother) or a weight, and most read several inputs at once. Chances (outbreaks, raids, beast attacks) are
curves of the village's own state, rolled from a seeded hash of (world seed, region, day), so the same world tells the
same story.

## One settlement, one day (`FDAPlightMath::Step`)

Inputs (`FDAPlightInputs`) come from what the simulation holds: village health's counts and levels (people, hunger,
grain, plots, recent deaths, crimes, Rootrot), people founded, homes, soldiers still alive, food held, fields rotted
lately, season, weather, distance to the nearest town/hold/city, placed public works' integrity, bandits and beasts nearby.

| Cause | What drives it | What it does to the world |
|---|---|---|
| Famine | hunger level; days of stores per head, weighted by season (thin stores matter most going into winter) | (the hunger is already real) |
| Sickness | susceptible / sick / recovered shares. Spread = base x crowding x hunger x fresh dead x season; recovery = base x how fed. Outbreaks start from *ripeness* (R0 x susceptible share), not a flat roll. Immunity wanes. | the sick lie abed: rest drained from that share of the living |
| Blight | Rootrot nearby, share of fields that rotted, weather | — |
| Broken works | placed public works' integrity if the region has any; otherwise wear (weather x season) against repair (free hands: not hungry, sick or lost). Each village starts somewhere in a seeded condition range, so some begin run-down. | — |
| Raiders | heat builds with full stores (lure) x lonely road x thin watch x bandits seen x season, then breaks as a raid. Raid pressure eases faster with a stronger watch. | food carried off (curve of the raid's size) |
| Wildlife | heat builds with season x isolation x beasts seen x hunger, breaks as an attack | people's safety drops |
| Lost labour | share of founders gone, plus the sick counted as part-missing | — |

Causes combine into one distress as `1 - product(1 - weight x pressure)`: two troubles are worse than one, never more
than everything. Wellbeing falls quickly toward `1 - distress` and recovers slowly, slower still for a village with
*scar* (recent hardship that fades with a half-life). Bands: Thriving, Healthy, Strained, Struggling, Desperate,
Collapsing. A village is *distressed* below `HealthyAt` and counts as recovered once it climbs back over
`HealthyAt + RecoveryMargin` (so it doesn't flicker).

## Pleas (`FDAPlightMath::BuildPleas`, `IDAQuestOfferSource`)

A distressed village asks about each cause at or over `AskAtPressure`, worst first, at most `MaxPleasPerVillage` causes.

- **What:** follows the cause. Famine asks for the food its own people eat; sickness for poultices, salves or bandages;
  blight for salt; broken works for planks, stone or logs; lost labour for pickaxes and axes; raiders and wildlife are
  hunts (bandits and brutes; wolves). Every list is a designer option.
- **How much and how soon:** severity (pressure, weighted by how far below healthy the village is) sets the amount (per
  living person for deliveries, per village for hunts) and the deadline: the worse it is, the bigger the ask and the
  shorter the time.
- **Parts:** a big need is split into parts (`MaxUnitsPerPart`, `MaxPartsPerPlea`), so several players can each take
  one and one player can bring part of it.
- **Trust:** pleas at or above `TrustedOnlyAtSeverity` go only to players the village trusts. Shunned players can take
  none (`EDAQuestResult::NotTrusted`).
- **Reward:** the village's going rate for the need, never more than `MaxPurseShare` of the speaker's purse. Paid out of
  the giver's purse through the normal quest escrow; no coin is created.
- **Who asks:** the villager most fitting for the cause (a farmer about famine, a carpenter about the works, a soldier
  about raiders), lowest ID first.

The quest subsystem puts these on the region's board after its own offers (`EDAQuestReason::Plight`); turn-in, escrow,
the quest log, saving (quest section v4) and the UI are unchanged. Offers come down when the village stops needing them;
taken pleas stay until their time is up. When a delivery is turned in, the cause is eased (`ApplyRelief`): the sick get
better, the works are mended, raiders cool. Remedies, salt and timber are used up on arrival; food and tools stay with the
village (and food sharing spreads the food).

With no players (the year test) nobody answers, and villages recover or worsen on their own.

## Deeds and standing (`FDAPlightMath::DeedStanding`, `FDAPlightStandingLedger`)

| Deed | When | Worth |
|---|---|---|
| Relieved / PartlyRelieved | a plea part turned in | severity x share of the whole need met x time left x how little they took for it x diminishing for repeat help |
| Ignored | in the village while it begged, didn't help, settled when it recovers | severity x hours present (passing through doesn't count) |
| Abandoned | took a plea and gave it up or let it run out | severity |
| Profiteered | sold the village's people what its trouble makes them need, far over the fair price | markup over the fair price (an average of fills while the village was healthy) x units x severity, capped per sale |

Standing is per player per village (-100..100) and per faction (a share of each village change). It fades with a
half-life. The welcome combines the village's own standing with part of the faction's: Shunned, Wary, Neutral, Welcome,
Trusted. Shunned players can't buy from or sell to the village's people (`WillTradeWith`, used by shops), can't take its
pleas, and aren't trusted with its worst. Prices are never read from standing.

## Memories and gossip

- **In the village:** each deed is reported to the NPC simulation as a fact: `Helped` for relief, new kinds `Abandoned`
  (walked past or dropped a plea) and `Profiteered`. Witnesses remember it and the existing gossip spreads it within the
  village, losing detail and growing as rumour does. Greetings weigh them (`AbandonedWeight`, `ProfiteeredWeight`) and
  dialogue has lines for them (`ReproachAbandoned`, `ReproachProfiteered`).
- **Between villages (`FDAPlightGossip`):** each deed becomes a story that travels at `KmPerDay`. When it reaches a
  village, its strength is distance x age x same faction or not; below `MinStrength` it's not heard. A village that hears
  it gives `EchoShare` x strength of the standing change, and a share of its people (curve of strength, capped by
  `MaxRumoursPerEcho`) pick it up as a rumour, as sure as the strength allows. Each village hears a story once.

## Tells

- A **plea banner** (pole with a rag) at the gate while the village is distressed.
- A **white cross by the well** while sickness is at or over `FouledWellAtSickness`.
- **Scorch marks** at an outlying home after a raid, for `ScorchWorldHours`.

These go through `UDAVillageHealthSubsystem::SetMarker`, so clients spawn them with the other markers. New marker kinds
`PleaBanner` and `Scorched` have grey-box shapes and optional meshes (`PleaBannerMesh`, `ScorchMesh`) in DarkAge Village
Health. TODO(art): both meshes.

## The year test

`DAWorldYear::FConfig::bPlight` (on) steps plight once a sim day in the headless year, with its effects on the world:
raids carry food off (counted, so item conservation still holds), the sick lie abed, beasts frighten people. The report
adds a plight line per season and a line per settlement that dipped. `CheckPlight` asks for at least 10% of settlements
to fall below healthy, at least 25% of those to recover on their own, and never more than 40% below healthy at once.

Stand-in run on this branch (g++ build of the pure code, not Unreal; the real numbers come from the editor build):
21 of 75 settlements fell below healthy, 12 recovered, at most 13 at once; causes at each village's low point were broken
works 6, raiders 5, famine 4, wildlife 4, sickness 2. Survival checks: 0 breaches, with and without daily routines.

## Saving

World section `DAVillagePlight` v1: every settlement's state, standing (villages and factions), stories on the road, open
pleas with who took them, presence, fair prices, the last day stepped and food carried off. Written sorted; read with
every value checked, refused whole on any bad value. Quest section `DAQuests` is now v4 (allows `EDAQuestReason::Plight`;
versions 1 to 3 still load). NPC memory saves now accept the two new fact kinds.

## Open questions for the designer

1. Should **reputation shift who is offered which pleas** more strongly, e.g. a Trusted player sees a village's pleas
   before anyone else, or should every eligible player see the same board (current)?
2. **Sickness deaths:** sickness drains rest today; should a bad outbreak also kill (permadeath is part of the world), and
   who should be most at risk?
3. **Raided food:** raiders' loot leaves the economy today (`FoodCarriedOff`). Should it instead go to a bandit camp
   players can raid back?
4. **Renown discounts:** the older renown system (`FDARenownReaction`) still gives friendly discounts and hostile
   surcharges at shops, which breaks "one price for everyone". Plight doesn't use it; should renown's price effects go too?
5. **Ignored** is only judged when a village recovers. Should a long, unrecovered crisis also count against those who
   walked past, and after how long?
