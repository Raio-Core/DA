# 14 — Lore Enemies and Bosses (UNBUILT)

Enemies drawn from the world pack (`Docs/Lore`), added as code presets in `DAEncounters` so they fight and drop loot
before any asset exists. An enemy or boss asset with the same ID replaces the preset (`DAEnemyPresets::FindDefinition`).
Nothing here has been compiled in Unreal yet.

## What there is
| Group | IDs | Faction | Notes |
|---|---|---|---|
| Rootrot beasts | `Enemy_Rootrot_Cur`, `_Wolf`, `_Boar`, `_Stag`, `_Bear` | `Rootrot` | Animals that took the root-sickness. No coin; they butcher into grey-veined meat and hide. |
| Root-touched | `Enemy_Rootrot_Wretch`, `_Husk` | `Rootrot` | People taken by the Rootrot. A few coins, Rootrot matter. |
| Roots | `Enemy_Rootrot_Runner`, `_Rejoined` | `Rootrot` | Severed runs and a run grown back together. Slow, long reach. |
| Outlaws | `Enemy_Outlaw_<Power>` (10) | `Bandits` | One per power, e.g. Hearthcrown Poacher, Ward Rolls-Thief. `OriginFaction` says which power. |
| Deserters | `Enemy_Deserter_<Power>` (10) | `Bandits` | One per power, e.g. Ironhold Gate-Warden Deserter (plate, hammer). |
| Bosses | `Boss_GraftKnot`, `Boss_SealEater`, `Boss_PyreWarden`, `Boss_HillReturned` | Rootrot or Bandits | Three phases each, five telegraphed attacks, one trophy that always drops. |

`<Power>` is the faction ID without `Faction_`: EmberCrown, Wyrdkin, GreyCloister, SteppeHosts, FreeCompanies,
Netwardens, IronholdClans, Rootwise, LastWard, Wellkeepers. Display names follow `Docs/TDD/13-World-Content.md`.

New definition fields: `Description` (one or two lines of lore), `OriginFaction` (outlaws and deserters), and
`bRootrotTouched`. The kill event carries both of the last two, so quests, rumours and standing can tell a Hearthcrown
deserter from a Barrow oathbreaker, and the Order of the Ashen Bell can care about Rootrot kills.

## Items added (DAItem code presets)
Rootrot matter: `Item_PaleRoot`, `Item_GreySap`, `Item_BlightedMeat` (spoiled), `Item_BlightedHide`, plus
`Item_RootWardensTally`, `Item_GraftingKnife` (dagger) and `Item_RootHook` (spear). Trophies (tag `Item.Trophy`):
`Item_WarlordBanner`, `Item_GraftHeartwood`, `Item_CompanySeal`, `Item_PyreBell`, `Item_RootBoundTorc`.
New tags: `Item.Material.Rootrot`, `Item.Trophy`. New recipe: `Recipe_TanBlightedHide` (3 grey-veined hides and 1 salt
make 1 leather). Every loot entry names either a code preset or an item in `Content/DarkAge/Data/Items.json`; a test
checks this.

## Placing them in a level
`ADAEnemySpawnRegion` already had a `StarterTable` dropdown (used when no `SpawnTable` asset is set and
`bUseStarterTableWhenEmpty` is on). It now offers three more choices:
- `Rootrot`: blighted ground (wretches, curs, wolves, runners, the odd husk, rejoined root or bear).
- `OutlawCamp`: set `StarterFaction`, e.g. `Faction_LastWard`. That power's outlaws, a deserter or two, the odd bandit.
- `BossLair`: set `StarterBoss`, e.g. `Boss_SealEater`. Exactly one boss on a 30-minute respawn, plus fitting followers.

The new values are added at the end of the list, so regions already placed keep Wilds, HuntingGrounds or Uplands.

## Tests
`DA.Encounters.Lore` (8 tests): IDs unique and every preset builds, every power has an outlaw and a deserter, the
Rootrot is blighted, bosses have phases and trophies, loot names known items, spawn tables are seeded and only name
presets, the starter table picker, and the Rootrot items and recipe.

## Hunt quests ask for what lives nearby
Hunt quests used to ask every town for the same four enemies (bandit, wolf, skeleton, brute). Now, when the board for a
region refills, `UDAQuestSubsystem` gathers every `ADAEnemySpawnRegion` in the world and what it fields
(`GetEnemyIds`), and `DAQuestHostiles::Pick` chooses the targets:
- spawn regions whose `RegionName` is the town's region always count (a designer tied them to the town);
- otherwise, regions within `NearbyHostileRadiusCm` (default 400 m) of the town's centre, the average of its people's
  home locations, nearest first;
- each enemy once, at most `MaxHuntKinds` (default 4) so the quest text stays readable;
- never bosses (a boss lair's followers become the hunt instead) and never shy or defensive animals.

A region listed by hand in `Rules.RegionHostiles` keeps its list; if nothing is near, `DefaultHostiles` is used as
before. Settings: Project Settings > Game > DarkAge Quests > Quests|Hunt (`bHostilesFromNearbySpawns`, on by default).
So a village by a Rootrot field asks for root-touched wretches and rootsick boar, and a town beside a Hearthcrown camp
asks for poachers and levy deserters. Kill credit is unchanged: any listed enemy counts.

## Kills earn standing with the powers that care
Outside battles, kills now add faction standing to every player who helped (the same participants who share the coin),
in the battle ledger that is already saved and already gates joining battles (`FDAKillStandingRules`, `KillStanding` in the livelihood
settings, under Battles):
- an outlaw or deserter: with the power it came from, `OriginStandingPerLevel` x level (0.2: a level 3 outlaw gives 0.6,
  a level 4 deserter 0.8);
- anything Rootrot-touched: per level with the Order of the Ashen Bell (0.15), the Rootwise (0.1) and the Wellkeepers
  (0.05), editable as a map;
- bosses count `BossMultiplier` (5) times over, capped at `MaxPerKill` (15) per power per kill. The One the Hills Gave
  Back counts with the Barrow Clans and with the Rootrot's enemies.

Battle soldiers are skipped here; battles score them as before. The kill listener now runs even with battles turned off.

## Not done
- No meshes or animations: every preset uses the default enemy body until an asset sets `CharacterClass` and visuals.
- Rumours do not read `OriginFaction` or `bRootrotTouched` yet, and quest dialogue does not mention the enemy's power.
- No on-screen notice when standing changes.
- Posture and heavy attacks: set after the combat hit path landed, in one table (`DAEnemyCombatWeight`). Bosses 300 (Warlord,
  Seal-Eater), 320 (Pyre-Warden), 360 (Hills Gave Back), 450 (Knot); elites 150-220; everyone else keeps 100. Slams,
  charges, whirls and overheads are heavy, and every heavy attack telegraphs for 0.8s or more. Tuned on paper only.
- Bosses are tuned on paper only; play them before trusting the numbers.
