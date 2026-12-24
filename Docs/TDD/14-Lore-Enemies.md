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
| Barrow dead | `Enemy_Barrow_Warrior`, `Enemy_Barrow_Ghoul`, `Boss_BarrowWight` | `Undead` | Live in barrow dungeons (`16-Barrow-Dungeons.md`). No coin; bone, catalysts and the wight's crown. Unbuilt. |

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

## Bodies

Every lore enemy, and the bandit, soldier, skeleton, brute and Hollow Warlord, has a look in
`Content/DarkAge/Data/CreatureLooks.json`, worn through the same `UDACreatureBodyComponent` as the animals
([14-Wildlife](14-Wildlife.md)). For people it adds two things to a look:

- `Outfit`: skeletal clothes on the body's own skeleton, following its pose, as on NPCs.
- `Props`: static meshes on a bone. `Grip` is the point of the prop that sits in the hand, as fractions of its box, so a
  sword is held near its foot whatever pivot the pack gave it. A look with `Props` and no `Mesh` is all props.

Clips whose skeleton is not linked to the body's are skipped and logged once, so an unlinked pack means a stiff enemy
and never a mangled one. Nothing cosmetic is made on a dedicated server.

| Who | Body | In hand |
| --- | --- | --- |
| Outlaws, deserters, bandit, soldier | ROG townsfolk bodies (3 men : 1 woman), clothes by power | by fighting style |
| Brute, Seal-Eater, Pyre-Warden | the same bodies, larger | hammer; sword and shield; mallet and torch |
| Skeleton, Hollow Warlord | Skeleton Knight Modular | old sword; great sword |
| Root-touched wretch and husk, the One the Hills Gave Back | draugr, husk and boss with dead boughs through the back | nothing; great axe |
| Rootrot cur, wolf, boar, stag | Animal Variety Pack bodies, resized | |
| Severed runner, rejoined root, the Knot at the Graft-Stone | dead wood from the Dragon Cave pack; they glide and topple | |

Stand-ins, for want of a model in the owned packs: hook = long spear, flail = mallet, sling = a club in hand, rider =
axe on foot. Hit shapes come from the telegraph, never from the weapon model.

### Setting up the packs (once per machine)

The packs are licensed and git-ignored. Copies skip files already there (`/XC /XN /XO`). Editor closed, PowerShell:

```powershell
$src = "D:\Work Station\Projects\UE\PreMade"
$dst = "D:\Work Station\Projects\UE\DA\Content"
$packs = @(
  @("Drowned Knight - Draugr Undead Zombie Monster Set-d9bcd012", "YI_NPC"),
  @("Decayed Soldier - Draugr Undead Zombie Monster Set-de06b7a9", "YI_NPC"),
  @("Skeleton Knight Modular-fc3a309a", "SKnight_modular"),
  @("Flexible Combat System - Basic-40d402ad", "FlexibleCombatSystem"),
  @("Death Animations - MoCap Pack-2b00697b", "Deaths"),
  @("Dark Medieval Environment Megapack ( Dark Medieval Village Dark Medieval Dark )-ac4b8c18", "DarkMedieval"),
  @("Weapon Pack Melee 02-fa1d7e51", "WeaponsPack02"),
  @("[UE4] Ultimate Inventory System V1-9b5a0e8d", "ResourcePack"),
  @("Dragon Cave-a7000a7c", "DragonCave"))
foreach ($p in $packs) { robocopy "$src\$($p[0])\Content\$($p[1])" "$dst\$($p[1])" /E /XC /XN /XO /XD Icons /NFL /NDL }
```

Then link the skeletons, once, with `scripts/editor/link_enemy_skeletons.py` (its header has the command). Its log lists
`LINK OK`, `LINK FAILED` with what to set by hand, and `MISSING` for any asset path that did not load.

### To check in play

- Feet on the ground and facing forward (`MeshHeight`, `MeshYaw`), feet not sliding (`WalkAnimSpeed`, `RunAnimSpeed`).
- Weapons sit in the hand, blade up and edge forward (`Location`, `Rotation`). The offsets were worked out from the
  mesh sizes, not seen in the editor; the crossbow, shield and back boughs are the likeliest to need turning.
- Draugr, skeleton and human bodies all swing, walk and fall on the linked clips.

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
- `Enemy_Rootrot_Bear` has no body: no owned pack looked at has a bear.
- Loosing a bow, a bolt or a sling stone has no clip, only its ground marker.
- The roots are still meshes moved about; they need a writhing animation or material.
- Rumours do not read `OriginFaction` or `bRootrotTouched` yet, and quest dialogue does not mention the enemy's power.
- No on-screen notice when standing changes.
- Posture and heavy attacks: set after the combat hit path landed, in one table (`DAEnemyCombatWeight`). Bosses 300 (Warlord,
  Seal-Eater), 320 (Pyre-Warden), 340 (Barrow-Wight), 360 (Hills Gave Back), 450 (Knot); elites 150-220; barrow warriors 130; everyone else keeps 100. Slams,
  charges, whirls and overheads are heavy, and every heavy attack telegraphs for 0.8s or more. Tuned on paper only.
- Bosses are tuned on paper only; play them before trusting the numbers.
