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
`ADAEnemySpawnRegion` has a new `BuiltInTable` dropdown, used when no `SpawnTable` asset is set:
- `Wilds` and `HuntingGrounds`: the existing starter tables.
- `Rootrot`: blighted ground (wretches, curs, wolves, runners, the odd husk, rejoined root or bear).
- `OutlawCamp`: set `BuiltInFaction`, e.g. `Faction_LastWard`. That power's outlaws, a deserter or two, the odd bandit.
- `BossLair`: set `BuiltInBoss`, e.g. `Boss_SealEater`. Exactly one boss on a 30-minute respawn, plus fitting followers.

Placed regions keep working: with `BuiltInTable` left at `None`, `bUseStarterTableWhenEmpty` still fills the region
from the Wilds table as before.

## Tests
`DA.Encounters.Lore` (8 tests): IDs unique and every preset builds, every power has an outlaw and a deserter, the
Rootrot is blighted, bosses have phases and trophies, loot names known items, spawn tables are seeded and only name
presets, the built-in table picker, and the Rootrot items and recipe.

## Not done
- No meshes or animations: every preset uses the default enemy body until an asset sets `CharacterClass` and visuals.
- Quests and rumours do not read `OriginFaction` or `bRootrotTouched` yet.
- Bosses are tuned on paper only; play them before trusting the numbers.
