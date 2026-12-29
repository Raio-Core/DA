# Enemies, Bosses and Spawns

Hostile creatures in DarkAge are data-driven and fully server-authoritative. A `UDAEnemyDefinition` says what a kind of enemy is (stats, telegraphed attacks, loot, faction, aggro and leash); `ADAEnemyCharacter` runs it on the server with its own ability system and the shared damage pipeline, so player hits, shields, crits, parries and dodge i-frames all work on it; a pure `FDAEnemyBrain` decides when to chase, attack, give up and walk home; `ADAEnemySpawnRegion` keeps a patch of ground populated from a `UDASpawnTable`. Bosses (`UDABossDefinition`, `ADABossCharacter`) fight in phases. Every enemy of the starter set and the world lore exists as a code preset, so the world fights and drops loot before any asset is made; an asset with the same ID replaces the preset.

All of this lives in module `DAEncounters` (`Source/DAEncounters`). Wild animals are enemies too, with an extra animal brain; they are covered in [Wildlife and Animals](Wildlife-and-Animals).

---

## How it plays

1. Enemies wait at their home point. A live player who comes within the aggro radius (12 m by default) is noticed, and the enemy walks at them.
2. When an attack is ready and the player is inside its distance band, the enemy stops, turns, and a telegraph appears on the ground: a circle, a cone or a line. The shape is fixed where it was drawn and never follows the target.
3. After the windup (at least 0.6 s for every attack), damage lands on every player whose body is inside the shape at that moment. Dodging out, or dodging so the i-frames cover the moment it lands, avoids it. Blocking and parrying answer it the same way they answer a player's swing.
4. The enemy is then committed for its recovery time, a window to hit back.
5. Hits and parries wear down its posture. When posture breaks, whatever it was winding up never lands and it stands open for 2.5 s; a parry alone gives a shorter stagger and only a riposte does extra damage.
6. If it is pulled more than its leash radius (30 m by default) from home, or goes 10 s without being near its target or being hurt, it drops the target and walks home ignoring everyone, healing to full on arrival. It cannot be kited, reset and farmed.
7. When it dies, everyone who did at least 10% of the damage (and party members nearby) counts as having helped: coin is split between them straight into their wallets, and the item drops go into a loot container the killer may open first for 15 s.
8. Bosses change phase as their health falls: they roar for 2 s, then use more of their attacks, hit harder, move faster or attack more often. If everyone dies or leaves, a boss walks home, heals and starts again from its first phase.
9. A spawn region replaces each dead enemy after its respawn time, somewhere else in the region and away from the living ones. Boss lairs hold one boss on a 30-minute respawn.
10. Killing outlaws and deserters earns standing with the power they came from, and killing anything Rootrot-touched earns standing with the powers that fight the blight.

---

## Rules and numbers

### Definition defaults (`UDAEnemyDefinition`, `DAEnemyDefinition.h`)

| Field | Default | Meaning |
|---|---|---|
| `DisplayName`, `Description` | | Nameplate and one or two lines of lore |
| `Faction` | | `Bandits`, `Undead`, `Rootrot`, `Beasts`, `Wildlife`... Enemies of one faction never fight each other |
| `OriginFaction` | None | For outlaws and deserters: the power they came from |
| `bRootrotTouched` | false | Blighted: grey-veined meat, Rootrot matter, and the Order cares that it dies |
| `Level` | 1 | Shown on the nameplate; scales quest rewards and kill standing |
| `ActorClass` | empty | Blueprint subclass of `ADAEnemyCharacter` with mesh and animation; empty = the plain C++ class |
| `MaxHealth` | 100 | |
| `DamageReduction` | 0 | Percent of incoming damage removed, 0 to 90 |
| `MaxPosture` | 100 | 0 = never staggers |
| `ParryStaggerScale` | 1.0 | Times the parry stagger times in Project Settings > DarkAge Combat; 0 = shrugs parries off |
| `ParryStaggerMontage`, `ParryStaggerSound` | empty | Cosmetic; empty sound uses the combat settings' sound |
| `ArmourClass` | None | How weapons land: hide is Leather, a bear's coat Mail, a knight's harness Plate |
| `ChaseSpeed` | 450 cm/s | Players run at about 600 |
| `Aggro` (`FDAAggroRules`) | see below | |
| `Attacks` | one "Swing" | At least one |
| `Animal` (`FDAWildAnimalRules`) | off | See [Wildlife and Animals](Wildlife-and-Animals) |
| `Loot` (`FDALootTable`) | empty | |
| `LootExclusiveSeconds` | 15 s | Only the killer may loot at first |
| `MinContributionShare` | 0.1 | Share of damage needed to count as having helped |
| `CorpseSeconds` | 8 s | |

### Aggro and leash (`FDAAggroRules`)

| Field | Default | Meaning |
|---|---|---|
| `AggroRadius` | 1200 cm | A living player this close is noticed |
| `LeashRadius` | 3000 cm | Beyond this from home, the enemy drops its target and walks home |
| `GiveUpSeconds` | 10 s | Gives up if not within aggro radius of its target and not hurt for this long |
| `bHealFullOnReset` | true | Heals health and posture on arriving home |

`FDAEnemyBrain::HomeArrivedRadius` is 150 cm. Validation requires `LeashRadius` > `AggroRadius`.

### Attacks (`FDAEnemyAttack`)

| Field | Default | Meaning |
|---|---|---|
| `Name` | | For logs, the telegraph and attack clips ("Cleave", "Ground Slam") |
| `Shape` (`FDAAttackShape`) | Cone, reach 250 cm, 90 degrees, line width 200 cm | |
| `Damage` | 15 | Before the target's reduction |
| `bHeavy` | false | Wears down a guard as fast as a player's heavy attack |
| `WindupSeconds` | 0.9 s | Telegraph to damage; at least `FDAEnemyAttack::MinWindupSeconds` = 0.6 s |
| `RecoverSeconds` | 0.8 s | Committed after the damage |
| `CooldownSeconds` | 2 s | Counted from the start of the telegraph |
| `MinTargetDistance` / `MaxTargetDistance` | 0 / 220 cm | The attack only starts with the target in this band |
| `Weight` | 1 | Relative chance among possible attacks |
| `Montage` | empty | Cosmetic; never decides damage |

Shapes (`EDAAttackShapeKind`), all flat on the ground:

| Kind | Test (`FDAAttackShape::Contains`) | Max distance |
|---|---|---|
| `Circle` | flat distance from origin at most `Reach` | `Reach` |
| `Cone` | within `Reach` and within half of `ConeAngleDegrees` of the facing | `Reach` |
| `Line` | 0 to `Reach` along the facing and at most half of `LineWidth` to either side | sqrt(`Reach`^2 + (`LineWidth`/2)^2) |

When the hit resolves, each player's position is nudged towards the origin by their capsule radius, so a body that overlaps the edge is hit as the drawn shape suggests.

Attack choice (`FDAEnemyAttackSelector::Pick`): among the allowed attacks (all, or a boss phase's list) that are off cooldown and whose band contains the target distance, drop the last attack used if another qualifies, then pick by `Weight`.

Validation (`FDAEnemyAttack::Validate`): windup at least 0.6 s, max distance at least min distance, weight at least 1, damage not negative.

### Posture and heavy attacks (`DAEnemyCombatWeight`)

Applied to every code preset after it is built. Everyone not listed keeps 100 posture.

| ID | `MaxPosture` |
|---|---|
| `Boss_Warlord` | 300 |
| `Boss_SealEater` | 300 |
| `Boss_PyreWarden` | 320 |
| `Boss_HillReturned` | 360 |
| `Boss_GraftKnot` | 450 |
| `Enemy_Rootrot_Rejoined` | 220 |
| `Enemy_Rootrot_Bear` | 200 |
| `Animal_Bear` | 180 |
| `Enemy_Brute` | 160 |
| `Enemy_Deserter_IronholdClans` | 150 |

Attacks with these names are `bHeavy`: Ground Slam, Rear and Slam, Anvil Slam, Upheaval, Thorn Ring, Burn It Standing, Burst, Root Grasp, Charge, Tendril Charge, Runner Strike, Rush, Firebreak, Overhead, Heavy Swing, Whirlwind, Captain's Whirl. Each of them has a windup of 0.8 s or more. Posture recovers on each think (`StepPostureRegen`), and a posture break lasts `PostureBreakDurationSeconds` (2.5 s in `DACombatTuning.h`, minimum 0.2 s), after which posture refills. See [Combat](Combat) for the player side.

### Loot

`FDALootTable`: `Entries` (`FDALootEntry`: item and min count, `MaxCount`, `ChanceBasisPoints` where 10000 = always and 2500 = one in four) plus `MinCoins` / `MaxCoins` (smallest coin units; `MaxCoins` 0 = no coin).

`FDALootRoll::Roll(Table, Seed)`:

- For each entry, in order, draw a chance roll below 10000 and a count roll, always, even for entries that cannot drop, so editing one entry's chance never changes the rolls after it.
- An entry drops if its chance roll is below `ChanceBasisPoints`; count is uniform from min to max.
- Coin is uniform from `MinCoins` (clamped to 0..max) to `MaxCoins`.

At a kill (`ADAEnemyCharacter::PayOutLoot`): the seed mixes the spawn seed, the frame counter and the ID, and is logged so a disputed kill can be replayed. Coin goes straight to every participant's wallet, split by `FDAEnemyContribution::SplitCoins` (equal shares; the first `remainder` participants get one more, so nothing is lost or created). Items that are not known to the item catalogue are skipped with a warning; the rest go into an `ADALootContainer` with `ExclusiveLootSeconds` = the definition's `LootExclusiveSeconds`, owned by the killer, under the zone tier at the death spot.

### Starter enemy presets (`DAEnemyPresets.cpp`)

| ID | Name | Faction | Level | Health | Reduction | Armour | Chase | Coin | Attacks (shape reach, damage, windup / recover / cooldown, band) |
|---|---|---|---|---|---|---|---|---|---|
| `Enemy_Bandit` | Bandit | Bandits | 2 | 80 | 0 | None | 450 | 8-40 | Swing: cone 210 / 100 deg, 12, 0.8 / 0.9 / 1.5, 0-190 |
| `Enemy_Skeleton` | Skeleton | Undead | 2 | 60 | 0 | None | 380 | 3-20 | Slash: cone 230 / 140 deg, 10, 0.9 / 1.0 / 1.8, 0-210 |
| `Enemy_Brute` | Brute | Bandits | 4 | 220 | 10 | None | 400 | 30-120 | Heavy Swing: cone 260 / 110 deg, 18, 0.9 / 1.1 / 2, 0-240; Ground Slam: circle 320, 25, 1.2 / 1.4 / 5, 0-300 |
| `Enemy_Soldier` | Soldier | set per battle | 3 | 120 | 5 | Mail | 470 | none | Cut: cone 220 / 100 deg, 14, 0.7 / 0.8 / 1.4, 0-200; Thrust: line 300 x 120, 16, 0.8 / 0.9 / 3, 0-280 |
| `Enemy_Wolf` | Wolf | Beasts | 1 | 45 | 0 | Leather | 650 | none (butchered) | Bite and Lunge (see [Wildlife and Animals](Wildlife-and-Animals)) |
| `Boss_Warlord` | The Hollow Warlord | Bandits | 8 | 700 | 15 | None | 480 | 600-1400 | see Bosses |

Brute `GiveUpSeconds` 14. Soldier `AggroRadius` 2500, `LeashRadius` 5000; it carries no coin, because a war pays in standing and ground (see [Livelihoods and Jobs](Livelihoods-and-Jobs)). The animals `Animal_Deer`, `_Hare`, `_Boar`, `_Bear`, `_Fox` and `_Horse` are on the wildlife page.

### Lore enemies: the Rootrot (`DAEnemyLorePresets.cpp`)

Nine enemies of faction `Rootrot`, all `bRootrotTouched`. The five beasts are aggressive animals (butchered for blighted meat and hide, no coin); the root-touched and the roots drop loot.

| ID | Name | Level | Health | Red. | Armour | Chase | Aggro / leash / give up | Attacks | Drops |
|---|---|---|---|---|---|---|---|---|---|
| `Enemy_Rootrot_Cur` | Root-Fed Cur | 2 | 35 | 0 | None | 680 | 1600 / 3000 / 10 | Snap (cone 150, 6, 0.6 s), Leap (line 400 x 140, 9, 0.7 s, 200-400) | butchery: `Item_BlightedMeat` 1, `Item_BlightedHide` 1 at 50%, `Item_Bone` 1. Pack: herd radius 15 m |
| `Enemy_Rootrot_Wolf` | Grey-Veined Wolf | 3 | 70 | 0 | Leather | 660 | 1700 / 3000 / 10 | Bite (cone 170, 10), Lunge (line 480 x 160, 13, 220-480), Grey Retch (cone 260 / 60 deg, 9, 1.0 s, cooldown 8) | butchery: blighted meat 1-2, hide 1, bone 1-2, `Item_PaleRoot` 1 at 25% |
| `Enemy_Rootrot_Boar` | Rootsick Boar | 3 | 120 | 0 | Leather | 540 | 1200 / 3000 / 10 | Gore (cone 180, 14), Charge (line 650 x 140, 18, 0.9 s, 250-650) | butchery: blighted meat 2-3, hide 1, bone 1-2, pale root 1 at 25% |
| `Enemy_Rootrot_Stag` | Black-Leaf Stag | 4 | 140 | 0 | Leather | 600 | 1500 / 3000 / 10 | Antler Rake (cone 220 / 110 deg, 15), Charge (line 700 x 160, 20, 1.0 s, 300-700), Stamp (circle 220, 12) | butchery: blighted meat 2-4, hide 1-2, `Item_Antler` 1-2, pale root 1 at 40% |
| `Enemy_Rootrot_Bear` | Root-Gnawed Bear | 7 | 420 | 10 | Mail | 560 | 1200 / 4000 / 16 | Maul (cone 230, 26), Rear and Slam (circle 320, 34, 1.2 s), Grey Retch (cone 380 / 70 deg, 18, 1.1 s) | butchery: blighted meat 4-6, hide 1-2, bone 2-3, pale root 1-2, `Item_GreySap` 1 at 50%. Carcass 240 s |
| `Enemy_Rootrot_Wretch` | Root-Touched Wretch | 2 | 70 | 0 | Cloth | 400 | default | Claw (cone 170, 9), Grey Cough (cone 240 / 70 deg, 7, 0.9 s) | 0-6 coin; pale root 30%, grey sap 20%, `Item_UndyedGreyLinenShirt` 5% |
| `Enemy_Rootrot_Husk` | Root-Taken Husk | 4 | 160 | 10 | Leather | 340 | 1200 / 3000 / 14 | Root Fist (cone 220, 16), Tendril Lash (line 450 x 110, 14, 150-430), Burst (circle 280, 20, 1.2 s) | 0-10 coin; pale root 1-2 at 60%, grey sap 40%, `Item_RootWardensTally` 2% |
| `Enemy_Rootrot_Runner` | Severed Runner | 3 | 110 | 5 | Leather | 260 | 900 / 1800 / 10 | Lash (line 500 x 100, 12), Snare (circle 220, 10, 1.0 s) | pale root 1-3, grey sap 50% |
| `Enemy_Rootrot_Rejoined` | Rejoined Root | 6 | 380 | 15 | Mail | 200 | 1200 / 2200 / 18 | Thorn Sweep (cone 300 / 160 deg, 18), Upheaval (circle 380, 26, 1.3 s), Runner Strike (line 900 x 140, 22, 1.1 s, 300-850) | pale root 2-4, grey sap 1-2, `Item_GraftHeartwood` 15%. Corpse 20 s |

Rootrot spawn table (`CreateRootrotTable`): Wretch 2-3 (120 s), Cur 2-4 (90 s), Wolf 1-2 (150 s), Boar 0-2 (200 s), Runner 1-2 (180 s), Stag 0-1 (300 s), Husk 0-1 (300 s), Rejoined 0-1 (600 s), Bear 0-1 (900 s).

### Lore enemies: outlaws and deserters

One outlaw and one deserter per power, faction `Bandits`, `OriginFaction` = `Faction_<Power>`. IDs are `Enemy_Outlaw_<Power>` and `Enemy_Deserter_<Power>`, where `<Power>` is the faction ID without `Faction_`. Deserters are trained men: `AggroRadius` 1600 and `LeashRadius` 3600, and their style's damage is multiplied by 1.15. Ranged styles (Bow, Crossbow, Sling) notice from further than they shoot: `AggroRadius` 1900 and `LeashRadius` 4000 (this overrides the deserter values).

| Power | Kind | Name | Style | Level | Health | Red. | Armour | Chase | Coin | Item drops (chance) |
|---|---|---|---|---|---|---|---|---|---|---|
| EmberCrown (Hearthcrown) | Outlaw | Hearthcrown Poacher | Bow | 2 | 70 | 0 | None | 460 | 6-30 | arrows 3-8 (60%), raw meat 1-2 (40%), sack of rye 10%, yew hunting bow 3% |
| EmberCrown | Deserter | Hearthcrown Levy Deserter | Spear | 3 | 110 | 5 | Leather | 450 | 10-40 | keg of ale 8%, ashwood spear 4%, studded leather jerkin 2.5%, iron langseax 1.5% |
| Wyrdkin (Barrow Clans) | Outlaw | Barrow Oathbreaker | Axe | 3 | 100 | 0 | Leather | 470 | 4-24 | smoked ham 10%, fur-lined mittens 5%, antler-handled knife 4%, oak-hafted war axe 2% |
| Wyrdkin | Deserter | Barrow Feud-Runner | Bow | 3 | 85 | 0 | Leather | 480 | 4-24 | arrows 3-8 (60%), shed antlers 8%, elm short bow 3% |
| GreyCloister (Ashen Bell) | Outlaw | Ashen Zealot | Flail | 3 | 100 | 0 | Cloth | 450 | 0-10 | salt 1-2 (30%), prayer beads 25%, beeswax cake 15%, beeswax torch 15% |
| GreyCloister | Deserter | Fled Root-Cutter | Hook | 3 | 95 | 0 | Leather | 430 | 8-30 | pale root 1-2 (50%), grey sap 15%, iron-shod spade 3%, root hook 2% |
| SteppeHosts (Saltgrass) | Outlaw | Saltgrass Guest-Breaker | Rider | 3 | 90 | 0 | Leather | 560 | 8-34 | salt 1-3 (30%), sack of sea salt 12%, bone dice 6%, horseman's pick 3% |
| SteppeHosts | Deserter | Saltgrass Outrider | Bow | 4 | 110 | 5 | Leather | 540 | 10-40 | arrows 3-8 (60%), steppe horse bow 3%, horn lamellar 1.2% |
| FreeCompanies (Coinsworn) | Outlaw | Unpaid Sellsword | Sword | 3 | 115 | 5 | Mail | 450 | 20-70 | bone dice 15%, sealed wax tablet 8%, riveted short sword 3.5%, riveted mail shirt 1.5% |
| FreeCompanies | Deserter | Coinsworn Contract-Breaker | Crossbow | 4 | 120 | 10 | Mail | 440 | 30-90 | vellum ledger 6%, silver arm ring 4%, horn-and-sinew crossbow 2.5%, riveted brigand coat 1.5% |
| Netwardens | Outlaw | Netwarden Wrecker | Hook | 2 | 85 | 0 | None | 460 | 8-36 | iron fish hooks 15%, salted herring cask 10%, twine net 6%, train oil barrel 4% |
| Netwardens | Deserter | Netwarden Toll-Guard Deserter | Spear | 3 | 110 | 5 | Leather | 450 | 14-50 | crate of stockfish 9%, river-iron spear 3.5%, amber bead string 3%, river-iron seax 2.5% |
| IronholdClans | Outlaw | Ironhold Claim-Jumper | Axe | 3 | 110 | 5 | Leather | 420 | 10-40 | iron ore 1-3 (50%), bog iron ingot 6%, pickaxe 3% |
| IronholdClans | Deserter | Ironhold Gate-Warden Deserter | Hammer | 5 | 170 | 15 | Plate | 400 | 20-70 | iron ingot 1-2 (30%), war hammer 2.5%, iron maul 2%, iron greaves 1.5% |
| Rootwise | Outlaw | Rootwise Mire-Raider | Spear | 2 | 80 | 0 | None | 470 | 4-22 | herbs 1-3 (40%), dried fish bundle 10%, willow basket 6%, bog-iron spear 3% |
| Rootwise | Deserter | Rootwise Sluice-Breaker | Sling | 3 | 85 | 0 | Leather | 470 | 6-26 | pale root 20%, braided wool sling 4%, bog-iron seax 2.5% |
| LastWard | Outlaw | Ward Rolls-Thief | Knife | 3 | 75 | 0 | Cloth | 500 | 20-60 | vellum ledger 15%, sealed wax tablet 15%, iron dagger 3%, root-warden's tally 3% |
| LastWard | Deserter | Last Ward Crossbow Deserter | Crossbow | 4 | 120 | 10 | Mail | 440 | 20-60 | iron-rimmed helm 2%, horn-and-sinew crossbow 3%, spangenhelm 1.5%, mail coif 1.5% |
| Wellkeepers | Outlaw | Wellkeeper Dry-Road Raider | Sling | 2 | 80 | 0 | Cloth | 500 | 10-40 | leather waterskin 20%, border salt cake 8%, honey pot 5%, braided wool sling 3% |
| Wellkeepers | Deserter | Wellkeeper Caravan Deserter | Sword | 3 | 110 | 5 | Leather | 460 | 16-56 | embroidered belt 6%, amber bead string 4%, long knife 3.5%, boiled leather cuirass 2% |

Every drop names an item that exists as a code preset or in `Content/DarkAge/Data/Items.json` (a test checks this); the IDs in code are the `Item_...` forms of the names above.

Fighting styles (each a fixed pair of attacks; base damage, deserters x 1.15):

| Style | Attack 1 | Attack 2 |
|---|---|---|
| Knife | Stab: cone 160 / 60 deg, 9, 0.6 / 0.6 / 1.0, 0-150 | Gut Cut: cone 180 / 80 deg, 15, 0.8 / 0.9 / 4, 0-170 |
| Spear | Thrust: line 320 x 110, 13, 0.8 / 0.9 / 1.6, 0-300 | Sweep: cone 260 / 120 deg, 10, 0.9 / 1.0 / 4, 0-230 |
| Bow | Loose: line 1600 x 90, 12, 1.0 / 0.8 / 2.5, 400-1500 | Knife: cone 150 / 70 deg, 7, 0.6 / 0.6 / 1.2, 0-140 |
| Crossbow | Bolt: line 1800 x 80, 20, 1.3 / 1.4 / 5, 400-1700 | Butt Stroke: cone 170 / 80 deg, 8, 0.7 / 0.7 / 1.5, 0-160 |
| Axe | Hack: cone 230 / 100 deg, 15, 0.8 / 1.0 / 1.6, 0-210 | Overhead (heavy): line 260 x 120, 24, 1.1 / 1.3 / 5, 0-240 |
| Hammer | Hammer Blow: cone 230 / 90 deg, 17, 0.9 / 1.0 / 1.8, 0-210 | Anvil Slam (heavy): circle 300, 26, 1.2 / 1.4 / 6, 0-260 |
| Rider | Pick Strike: cone 210 / 90 deg, 13, 0.7 / 0.8 / 1.4, 0-190 | Rush (heavy): line 650 x 150, 16, 0.9 / 1.1 / 6, 250-650 |
| Hook | Gaff: line 380 x 100, 11, 0.8 / 0.9 / 2, 0-360 | Cudgel: cone 200 / 100 deg, 12, 0.8 / 0.9 / 1.6, 0-180 |
| Flail | Scourge: cone 240 / 120 deg, 12, 0.8 / 0.9 / 1.5, 0-220 | Censer Ring: circle 280, 16, 1.0 / 1.2 / 6, 0-240 |
| Sword | Cut: cone 220 / 100 deg, 14, 0.7 / 0.8 / 1.4, 0-200 | Thrust: line 300 x 120, 16, 0.8 / 0.9 / 3, 0-280 |
| Sling | Sling Stone: line 1200 x 80, 9, 0.9 / 0.8 / 2, 350-1100 | Club: cone 190 / 90 deg, 10, 0.7 / 0.8 / 1.5, 0-170 |

Outlaw camp table (`CreateOutlawCampTable(OriginFaction)`): the power's outlaw 2-4 (120 s), its deserter 1-2 (180 s), `Enemy_Bandit` 0-2 (120 s). Returns no table for an unknown faction.

### Bosses

All bosses use `BossDefaults`: `CorpseSeconds` 30, `LootExclusiveSeconds` 30, `MinContributionShare` 0.05, `GiveUpSeconds` 20, and `PhaseTransitionSeconds` 2 (the roar; the boss is not invulnerable during it). Each always drops its trophy (tag `Item.Trophy`). Phases list the attack indices allowed, then damage, speed and cooldown multipliers.

**The Hollow Warlord** (`Boss_Warlord`, starter preset): Bandits, level 8, 700 health, 15% reduction, chase 480, 600-1400 coin, aggro 2200, leash 4500, posture 300.

| # | Attack | Shape | Damage | Windup / recover / cooldown | Band |
|---|---|---|---|---|---|
| 0 | Cleave | cone 330 / 120 deg | 25 | 0.9 / 1.0 / 2 | 0-300 |
| 1 | Ground Slam (heavy) | circle 450 | 35 | 1.3 / 1.5 / 6 | 0-400 |
| 2 | Charge (heavy) | line 1000 x 240 | 30 | 1.1 / 1.6 / 8 | 450-900 |
| 3 | Whirlwind (heavy) | circle 380 | 20 | 0.8 / 1.2 / 7 | 0-350 |

Phases: 100% {0, 1}; 60% {0, 1, 2} x1.15 damage, x1.1 speed; 30% {0, 1, 2, 3} x1.3 damage, x1.2 speed, x0.8 cooldown. Loot: `Item_WarlordBanner` always, `Item_MailShirt` 15%, `Item_Sword` 20%. "A captain of the old order's last muster who never stopped fighting the war that ended."

**The Knot at the Graft-Stone** (`Boss_GraftKnot`): Rootrot, `bRootrotTouched`, level 10, 1400 health, 20% reduction, Mail, chase 120 (barely moves; the fight is about its reach), no coin, aggro 2000, leash 2600, posture 450.

| # | Attack | Shape | Damage | Windup / recover / cooldown | Band |
|---|---|---|---|---|---|
| 0 | Root Lash | cone 380 / 120 deg | 26 | 0.9 / 1.0 / 2 | 0-350 |
| 1 | Upheaval (heavy) | circle 500 | 34 | 1.3 / 1.5 / 6 | 0-450 |
| 2 | Runner Strike (heavy) | line 1400 x 180 | 30 | 1.1 / 1.4 / 7 | 450-1300 |
| 3 | Grey Flood | cone 600 / 70 deg | 22 | 1.2 / 1.3 / 8 | 0-550 |
| 4 | Thorn Ring (heavy) | circle 700 | 28 | 1.6 / 1.8 / 12 | 0-650 |

Phases: 100% {0, 1}; 65% {0, 1, 2} x1.1; 35% {0-4} x1.25, cooldown x0.8. Loot: `Item_GraftHeartwood` (trophy), pale root 4-8, grey sap 2-4, `Item_GraftingKnife` 25%, root-warden's tally 20%.

**The Seal-Eater** (`Boss_SealEater`): Bandits, origin `Faction_FreeCompanies`, level 9, 950 health, 15%, Mail, chase 490, 800-1800 coin, aggro 2200, leash 4500, posture 300.

| # | Attack | Shape | Damage | Windup / recover / cooldown | Band |
|---|---|---|---|---|---|
| 0 | Cut | cone 260 / 110 deg | 22 | 0.7 / 0.8 / 1.6 | 0-240 |
| 1 | Lunge | line 500 x 140 | 26 | 0.9 / 1.0 / 4 | 200-480 |
| 2 | Call the Crossbows | line 1600 x 260 | 24 | 1.4 / 1.2 / 8 | 500-1500 |
| 3 | Shield Bash | cone 180 / 80 deg | 16 | 0.6 / 0.8 / 5 | 0-170 |
| 4 | Captain's Whirl (heavy) | circle 360 | 22 | 0.9 / 1.3 / 7 | 0-330 |

Phases: 100% {0, 1}; 60% {0-3} x1.1 damage, x1.05 speed; 30% {0-4} x1.25, x1.15, cooldown x0.8. Loot: `Item_CompanySeal` (trophy), pattern-welded sword 20%, riveted mail shirt 15%, vellum ledger 50%, silver arm ring 1-2 at 50%.

**The Pyre-Warden** (`Boss_PyreWarden`): Bandits, origin `Faction_GreyCloister`, level 9, 1000 health, 10%, Leather, chase 460, 200-600 coin, aggro 2200, leash 4200, posture 320.

| # | Attack | Shape | Damage | Windup / recover / cooldown | Band |
|---|---|---|---|---|---|
| 0 | Scourge | cone 280 / 120 deg | 22 | 0.8 / 0.9 / 1.6 | 0-260 |
| 1 | Censer Ring | circle 340 | 26 | 1.0 / 1.2 / 6 | 0-300 |
| 2 | Torch Sweep | cone 320 / 170 deg | 24 | 1.0 / 1.1 / 5 | 0-300 |
| 3 | Firebreak (heavy) | line 1100 x 220 | 28 | 1.2 / 1.4 / 8 | 300-1000 |
| 4 | Burn It Standing (heavy) | circle 650 | 36 | 1.8 / 2.0 / 14 | 0-600 |

Phases (four): 100% {0, 1}; 70% {0, 1, 2} x1.1; 40% {0-3} x1.2, x1.1 speed; 15% {0-4} x1.3, x1.1, cooldown x0.75. Loot: `Item_PyreBell` (trophy), salt 3-6, prayer beads 50%, beeswax cake 1-2 at 50%, `Item_Staff` 20%.

**The One the Hills Gave Back** (`Boss_HillReturned`): Rootrot, origin `Faction_Wyrdkin`, `bRootrotTouched`, level 11, 1200 health, 15%, Mail, chase 430, no coin, aggro 2000, leash 4000, posture 360.

| # | Attack | Shape | Damage | Windup / recover / cooldown | Band |
|---|---|---|---|---|---|
| 0 | Clan Axe | cone 300 / 110 deg | 26 | 0.8 / 1.0 / 1.8 | 0-280 |
| 1 | Root Grasp (heavy) | circle 420 | 24 | 1.1 / 1.3 / 6 | 0-380 |
| 2 | Barrow Howl | cone 520 / 150 deg | 18 | 1.0 / 1.2 / 8 | 0-480 |
| 3 | Tendril Charge (heavy) | line 1000 x 200 | 32 | 1.1 / 1.5 / 8 | 350-950 |

Phases: 100% {0, 1}; 55% {0-3} x1.15, x1.1 speed; 25% {0-3} x1.3, x1.2, cooldown x0.8. Loot: `Item_RootBoundTorc` (trophy), pale root 3-6, grey sap 1-3, antler-handled knife 30%, silver arm ring 40%.

Boss lair table (`CreateBossLairTable(BossId)`): the boss 1-1 on 1800 s, plus followers, min spacing 5 m:

| Boss | Followers |
|---|---|
| `Boss_Warlord` | Bandit 2-4 (180 s), Brute 0-1 (300 s) |
| `Boss_GraftKnot` | Severed Runner 2-3 (120 s), Rejoined Root 0-1 (600 s) |
| `Boss_SealEater` | Unpaid Sellsword 2-3 (180 s), Coinsworn Contract-Breaker 1-2 (240 s) |
| `Boss_PyreWarden` | Ashen Zealot 2-4 (180 s) |
| `Boss_HillReturned` | Root-Touched Wretch 2-3 (150 s), Root-Taken Husk 1-2 (240 s) |

### Rootrot items and the blighted-hide recipe

Code presets added for the lore (`DAItemPresets`): `Item_PaleRoot`, `Item_GreySap`, `Item_BlightedMeat` (spoiled), `Item_BlightedHide`, `Item_RootWardensTally`, `Item_GraftingKnife` (dagger), `Item_RootHook` (spear), and the trophies `Item_WarlordBanner`, `Item_GraftHeartwood`, `Item_CompanySeal`, `Item_PyreBell`, `Item_RootBoundTorc`. Tags `Item.Material.Rootrot` and `Item.Trophy`. `Recipe_TanBlightedHide` makes 1 leather from 3 grey-veined hides and 1 salt. See [Items, Recipes and Inventory](Items-Recipes-and-Inventory).

### Kill standing (`FDAKillStandingRules`, livelihood settings, under Battles)

Outside battles, every participant of a kill gets faction standing (the same battle ledger; no limit, gains shrink past 100):

| Field | Default | Meaning |
|---|---|---|
| `bEnabled` | true | |
| `OriginStandingPerLevel` | 0.2 | With the outlaw's or deserter's power, per level (level 3 outlaw: 0.6; level 4 deserter: 0.8) |
| `RootrotStandingPerLevel` | GreyCloister 0.15, Rootwise 0.1, Wellkeepers 0.05 | Per level, for anything Rootrot-touched |
| `BossMultiplier` | 5 | Bosses (definitions of class `UDABossDefinition`) count five times over |
| `MaxPerKill` | 15 | Cap per power per kill |

Battle soldiers are skipped; battles score them (`UDABattleSubsystem::ApplyKillStanding`).

---

## How it works

### Classes

| Class or struct | File (`Source/DAEncounters`) | Role |
|---|---|---|
| `UDAEnemyDefinition` | `Public/Enemies/DAEnemyDefinition.h` | Primary data asset type `DAEnemy`; the asset name is the stable ID |
| `FDAAggroRules` | same | Aggro, leash, give-up |
| `FDAEnemyAttack`, `FDAAttackShape`, `FDAAttackTelegraph` | `Public/Combat/` | Attacks and their replicated warning |
| `FDALootEntry`, `FDALootTable`, `FDALootRoll` | `Public/Enemies/DAEnemyLoot.h` | Seeded loot |
| `FDAEnemyContribution` | `Public/Enemies/DAEnemyContribution.h` | Damage per player, participants, coin split |
| `ADAEnemyCharacter` | `Public/Enemies/DAEnemyCharacter.h` | The enemy actor: `ACharacter` + `IAbilitySystemInterface` + `IDAInteractable` + `IDAServerInteractable` |
| `FDAEnemyBrain`, `FDAEnemyAttackSelector` | `Public/Enemies/DAEnemyBrain.h` | Pure decision rules |
| `UDASpawnTable`, `FDASpawnEntry`, `FDASpawnPlanner`, `EDAStarterSpawnTable` | `Public/Enemies/DASpawnTable.h` | Primary data asset type `DASpawnTable` |
| `ADAEnemySpawnRegion` | `Public/Enemies/DAEnemySpawnRegion.h` | Server-side populator |
| `UDABossDefinition`, `FDABossPhase`, `FDABossPhaseRules` | `Public/Boss/DABossDefinition.h` | Boss data |
| `ADABossCharacter` | `Public/Boss/DABossCharacter.h` | Phases on top of the enemy |
| `DAEnemyPresets` | `Public/Enemies/DAEnemyPresets.h` | Code presets and starter tables |
| `DAEnemyLorePresets` | `Private/Enemies/DAEnemyLorePresets.h` | The lore enemies |
| `DAEnemyCombatWeight` | `Private/Enemies/DAEnemyCombatWeight.h` | Posture and heavy flags |
| `UDACreatureBodyComponent` | `Public/Wildlife/DACreatureBodyComponent.h` | Bodies from `CreatureLooks.json` |

### Finding a definition

`DAEnemyPresets::FindDefinition(Id)` returns the `DAEnemy` asset with that name if the asset manager knows one, otherwise the shared preset (`FindPreset`, created once and kept rooted), otherwise null. `GetAllIds` lists the 12 starter IDs (`Enemy_Wolf`, `Enemy_Bandit`, `Enemy_Skeleton`, `Enemy_Brute`, `Boss_Warlord`, six animals, `Enemy_Soldier`) plus the 33 lore IDs (9 Rootrot, 20 outlaws and deserters, 4 bosses). `Create` makes boss IDs as `UDABossDefinition`.

### The enemy actor

`InitFromDefinition(Definition, Region, Home, Seed)` (server, before or right after spawning) sets the definition, region, home point and seeds (spawn seed, `LookSeed`, the drop random), registers animals with the herd subsystem, applies the look and stats, and starts the think timer (`ThinkIntervalSeconds` 0.2 s).

`ApplyStats` sets max health and health, zero shield, max posture and posture, the parry stagger scale (0 if `MaxPosture` is 0), damage reduction, zero crit, walk speed = `ChaseSpeed`, and a loose armour-class tag so weapons apply their armour multipliers (`FDAWeaponRules::ArmourClassTag`).

Each `Think`:

1. Boss hook `OnThink`; speed = `ChaseSpeed` x `GetSpeedMultiplier()`; posture regenerates by the think interval.
2. If staggered, busy (a boss roaring) or locked out of attacking, stop and return.
3. Animals that are not fighting are handled by the animal brain.
4. Target: the current target if still a live player it may target; else (unless walking home) whoever last hurt it, else the nearest live player within `AggroRadius` (`FindTarget`, flat distance). `CanTargetPlayer` lets battle soldiers narrow this to the other side.
5. Builds `FDAEnemyBrainInput` (now, self, home, target, last hurt time, a startable attack from the selector) and asks `FDAEnemyBrain::Think`.
6. Acts on the decision: drop target, start the attack, move to within 70% of the shortest attack band (at least 50 cm), or walk home (80 cm acceptance). On `bResetCompleted`, `CompleteReset` clears targets and contribution and heals if `bHealFullOnReset`.

```mermaid
stateDiagram-v2
    [*] --> Idle
    Idle --> Chasing: target within AggroRadius
    Idle --> Returning: pushed more than 150 cm from home
    Chasing --> Attacking: an attack can start
    Attacking --> Chasing: recovery over
    Chasing --> Returning: no target, beyond LeashRadius,\nor GiveUpSeconds without engagement or hurt
    Returning --> Idle: home (heal if bHealFullOnReset)
    Idle --> Dead
    Chasing --> Dead
    Attacking --> Dead
    Returning --> Dead
```

`StartAttack` stops, faces the target, fixes the telegraph origin and flat forward, fills `FDAAttackTelegraph` (serial +1, name, shape, origin, forward, windup, montage), forces a net update, sets the cooldown (`CooldownSeconds` x `GetCooldownMultiplier()`), adds `State.Attacking`, and sets two timers: `ResolveAttackHit` after the windup and `FinishAttack` after windup + recovery. `ResolveAttackHit` tests each live targetable player against the fixed shape and applies an `FDACombatHit` (damage x `GetDamageMultiplier()`, `bHeavy`, origin) through `FDACombatHits::ServerApply`, the same path as a player's swing, so dodge, parry and block all answer it and a parry can stagger the enemy.

Posture break (`HandlePostureBroken`): cuts the attack short (timers cleared, nothing lands), sets `bStaggered` and `State.PostureBroken`, and ends after `PostureBreakDurationSeconds`, refilling posture.

Damage taken (`HandleDamageTaken`): only hits on this enemy count; records last hurt time, adds damage per player ID to `FDAEnemyContribution`, and remembers the hitter as `ProvokedBy`.

Death (`HandleOutOfHealth`, server): stops thinking and timers, clears stagger, sets `State.Dead`, cancels abilities; participants are those with at least `MinContributionShare` of the damage, plus the killer, plus party members near the body (`UDAPartySubsystem::AddSharedKillCredit`); pays out loot; broadcasts `FDAEnemyKillEvent` through the static `OnEnemyKilledNative` (enemy, ID, faction, origin faction, Rootrot flag, region, level, location, killer, participants) and `OnDiedNative` for its spawner; multicasts the death; sets the life span to `CarcassSeconds` for animals or `CorpseSeconds` otherwise.

Who listens to the kill event: `UDAQuestSubsystem` (hunt credit), `UDABattleSubsystem` (kill standing and battle scoring) and `UDAChronicleRecorder` (boss kills for the Living Chronicle). The delegate is static and shared by every world, so listeners must filter by world.

Cosmetics (every machine with a screen): `OnTelegraphStarted`, `OnStaggered`, `OnParryStaggerChanged` and `OnDeathCosmetic` are Blueprint events; an optional `TelegraphSound` and `DeathSound`; the creature body plays an attack clip on a new telegraph and a death clip on death (no clip = ragdoll); `bDrawDebugTelegraph` (default true) draws the shape with debug lines in non-shipping builds until art exists.

### Bosses

`ADABossCharacter` overrides the enemy hooks. `GetAllowedAttackIndices`, `GetDamageMultiplier`, `GetCooldownMultiplier` and `GetSpeedMultiplier` come from the current `FDABossPhase`. `OnThink` moves the phase forward only (`FDABossPhaseRules::PhaseForHealth`: the last phase whose `StartsAtHealthPercent` is at or above current health), sets `BusyUntil` = now + `PhaseTransitionSeconds`, and plays `PhaseTransitionMontage` and the Blueprint `OnPhaseStarted` on every machine (`Phase` replicates). After a leash reset (idle at full health) the phase returns to 0. Windups are never shortened by a phase.

`FDABossPhaseRules::Validate`: at least one phase; the first at 100%; each next one lower; no empty phase; every index refers to an attack that exists.

### Spawn regions

`ADAEnemySpawnRegion` (not replicated; clients only see the enemies). At begin play on the server it loads `SpawnTable`, or, if none is set and `bUseStarterTableWhenEmpty`, builds the starter table chosen in `StarterTable` (reading `StarterFaction` for `OutlawCamp` and `StarterBoss` for `BossLair`). With no table the region stays empty and logs a warning.

| Property | Default | Meaning |
|---|---|---|
| `RegionName` | | Quests, rumours and kill events key off it; use the town's NPC home region name |
| `SpawnTable` | empty | A table asset always wins |
| `bUseStarterTableWhenEmpty` | true | |
| `StarterTable` | `Wilds` | `Wilds`, `HuntingGrounds`, `Uplands`, `Rootrot`, `OutlawCamp`, `BossLair`, `WildHerds` (new values are added at the end so placed regions keep their choice) |
| `StarterFaction` | None | For `OutlawCamp` |
| `StarterBoss` | None | For `BossLair` |
| `Radius` | 3000 cm | Enemies appear anywhere inside it |
| `LayoutSeed` | 0 | Changes the layout without changing the table |

`FDASpawnPlanner::Plan` rolls each entry's count once (uniform from min to max), places each enemy at a random offset inside the radius kept `MinSpacing` from the others when there is room, and a random yaw, all from one seed built from the region name and `LayoutSeed`. `SpawnSlot` finds the definition (refusing invalid ones with an error), keeps it alive, picks `ActorClass` or the plain `ADAEnemyCharacter`, traces for ground from 20 m above to 50 m below the region, lifts by the capsule half height, spawns deferred, and calls `InitFromDefinition` with a seed from the region, slot and spawn count. On a death, the slot gets a new offset away from the living (`PickOffset`) and respawns after the entry's `RespawnSeconds`. `GetEnemyIds` lists the IDs the table fields (entries with `MaxCount` above 0), used by hunt quests.

Where regions come from:

- `scripts/editor/place_wildlife.py`: 28 hunting grounds in `Lvl_SunderedReach` (see [Wildlife and Animals](Wildlife-and-Animals)).
- `UDAWorldPopulatorSubsystem` at run time: every site in the site file that is not a city, hold, town or village, with `OutlawCamp` for its faction, `Wilds` without one, or a `BossLair` with the next lore boss for a `ruin`; and two regions in `Lvl_Hollow` (see [World Map and Terrain](World-Map-and-Terrain)).
- `scripts/editor/build_hollow_level.py`: regions in `Lvl_Hollow` on the default `Wilds` table.
- By hand in any level.

### Hunt quests

When a region's board refills, `UDAQuestSubsystem` gathers every `ADAEnemySpawnRegion` and what it fields, and `DAQuestHostiles::Pick` chooses targets: regions whose `RegionName` is the town's region always count; otherwise regions within `NearbyHostileRadiusCm` (40,000 cm = 400 m) of the town centre (the average of its people's homes), nearest first; each enemy once; at most `MaxHuntKinds` (4); never bosses (a lair's followers become the hunt) and never shy or defensive animals. A region in `Rules.RegionHostiles` keeps its own list; with nothing near, `DefaultHostiles` is used. Setting `bHostilesFromNearbySpawns` (on by default) under Project Settings > Game > DarkAge Quests > Quests|Hunt.

### Enemy bodies

Every lore enemy, and the bandit, soldier, skeleton, brute and Hollow Warlord, has a look in `Content/DarkAge/Data/CreatureLooks.json`, worn through `UDACreatureBodyComponent` (the same as animals). For people a look adds:

- `Outfit`: skeletal clothes on the body's own skeleton, following its pose.
- `Props`: static meshes on a bone. `Grip` is the point of the prop that sits in the hand, as fractions of its box, so a sword is held near its foot whatever pivot the pack gave it; then `Location`, `Rotation` and `Scale`. A look with `Props` and no `Mesh` is all props.

| Who | Body | In hand |
|---|---|---|
| Outlaws, deserters, bandit, soldier | townsfolk bodies (3 men : 1 woman by look weight), clothes by power | by fighting style |
| Brute, Seal-Eater, Pyre-Warden | the same bodies, larger | hammer; sword and shield; mallet and torch |
| Skeleton (four looks), Hollow Warlord | Skeleton Knight Modular | old sword; great sword |
| Root-touched wretch and husk, the One the Hills Gave Back | draugr, husk and boss with dead boughs through the back | nothing; great axe |
| Rootrot cur, wolf, boar, stag | Animal Variety Pack bodies, resized | |
| Severed runner, rejoined root, the Knot at the Graft-Stone | dead wood from the Dragon Cave pack (all props: 2, 3 and 6 pieces); they glide and topple | |

Stand-ins for want of a model: hook = long spear, flail = mallet, sling = a club in hand, rider = axe on foot. Hit shapes come from the telegraph, never from the weapon model. Clips whose skeleton is not linked to the body's are skipped and logged once, so an unlinked pack gives a stiff enemy, never a mangled one. Nothing cosmetic is made on a dedicated server.

The packs are licensed and git-ignored; each machine copies them into `Content`, then runs `scripts/editor/link_enemy_skeletons.py` once (editor closed). It lists the clip packs' skeletons as compatible skeletons on every body's skeleton (they all use the UE4 mannequin's bone names), ticks Force Root Lock on attack and death clips, and logs `LINK OK`, `LINK FAILED` (with what to set by hand) and `MISSING`.

---

## Server authority and replication

| Replicated on `ADAEnemyCharacter` | Notes |
|---|---|
| `DefinitionId` (`OnRep_DefinitionId`) | Clients load the definition and apply the look |
| `Region` | |
| `Telegraph` (`OnRep_Telegraph`) | The serial tells clients a new one started |
| `bStaggered` (`OnRep_Staggered`) | |
| `bButchered` | |
| `LookSeed` | Same look on every machine |
| Health, posture, tags | Through its ability system and attribute set |
| `Phase` (`ADABossCharacter`, `OnRep_Phase`) | Phase cosmetics |
| `MulticastOnDeath` (reliable) | Death cosmetics |

Targeting, movement decisions, attack timing, hit tests, damage, posture, death, loot, coin and respawns are all server-side. The only client input is the generic interaction request for butchering. Spawn regions and the herd subsystem do not exist on clients.

---

## Data assets, settings and content

| Asset type | Class | Registered in `DefaultGame.ini` |
|---|---|---|
| `DAEnemy` | `/Script/DAEncounters.DAEnemyDefinition` (and `DABossDefinition`) | yes, under `/Game/DarkAge` |
| `DASpawnTable` | `/Script/DAEncounters.DASpawnTable` | yes, under `/Game/DarkAge` |

No enemy, boss or spawn table assets exist in `Content/DarkAge` today; everything runs on the code presets. Do not rename shipped enemy IDs.

To give an enemy a real look without the JSON: make a Blueprint of `ADAEnemyCharacter` (or `ADABossCharacter`) with mesh and animation, create a `DAEnemy` asset with the preset's ID, and point `ActorClass` at it.

Related settings: Project Settings > DarkAge Combat (parry stagger times, `PostureBreakDurationSeconds`, parry sound); Project Settings > Game > DarkAge Quests > Quests|Hunt; livelihood settings `KillStanding` under Battles; Project Settings > Game > DarkAge Wildlife (`bCreatureLooksEnabled`, body performance).

---

## Saving

Enemies are not saved. Regions refill from their tables on start-up. Kill standing goes into the battle ledger, which is saved by `DALivelihoods` (see [Server Persistence](Server-Persistence)).

---

## Console and admin commands

| Command | Role | What it does |
|---|---|---|
| `da enemies [filter]` (alias `animals`) | | Lists enemy and animal IDs |
| `da spawn <enemy id> [count]` (alias `summonenemy`) | Developer | Spawns where you look, facing you; the prefix can be left off (`da spawn wolf`). Validates the definition first. Up to `MaxSpawnCount` (30) per command |
| `da despawn [target \| <radius m> \| spawned]` (alias `remove`) | | Removes enemies and animals without loot |
| `da overlay enemies [on\|off]` (aliases `debug`, `ov`) | | Admin overlay of enemies (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)) |

---

## Tests

Filter `DA.` (with the dot).

| Test | Covers |
|---|---|
| `DA.Encounters.Brain.AggroLeashGiveUp` | The enemy state machine |
| `DA.Encounters.Attacks.Selector` | Cooldown, band, weighting, no repeat |
| `DA.Encounters.Shape.Contains` | Circle, cone and line tests |
| `DA.Encounters.Loot.SeededRoll` | Deterministic loot |
| `DA.Encounters.Contribution.Split` | Participants and the coin split |
| `DA.Encounters.Boss.Phases` | Phase selection and validation |
| `DA.Encounters.Presets.AllValidAndDodgeable` | Every preset validates; every windup at least 0.6 s |
| `DA.Encounters.CombatWeight.BossesAreHardToBreak` | Posture table |
| `DA.Encounters.CombatWeight.HeavyHitsAreSlowToCome` | Heavy attacks telegraph 0.8 s or more |
| `DA.Encounters.Lore.IdsUniqueAndBuild` | Every lore ID is unique and builds |
| `DA.Encounters.Lore.EveryPowerHasOutlawAndDeserter` | Ten powers, two each |
| `DA.Encounters.Lore.RootrotIsBlighted` | Rootrot flags and faction |
| `DA.Encounters.Lore.BossesHavePhasesAndTrophies` | Phases and trophies |
| `DA.Encounters.Lore.LootNamesKnownItems` | Every drop is a known item |
| `DA.Encounters.Lore.SpawnTables` | Lore tables are seeded and only name presets |
| `DA.Encounters.Lore.StarterTablePicker` | `CreateStarterTable` |
| `DA.Encounters.Lore.RootrotItemsAndRecipe` | Rootrot items and `Recipe_TanBlightedHide` |
| `DA.Encounters.Wildlife.EveryPresetHasALook`, `.LooksOutfitAndProps`, `.ShippedLooks` | Enemy bodies |

---

## Known gaps and open work

- **Bosses from code presets spawn without phases.** Spawn regions and `da spawn` use the definition's `ActorClass`, or the plain `ADAEnemyCharacter` when it is empty. No preset sets `ActorClass`, so a preset boss is a plain enemy: it may pick any of its attacks from the start, never roars or changes phase, and its phase multipliers never apply. A Blueprint of `ADABossCharacter` set as `ActorClass` (in a `DAEnemy` asset with the boss's ID) is needed until spawning chooses the boss class for boss definitions. Kill standing still treats them as bosses (it checks the definition class).
- The Sundered Reach site file has no `ruin` sites, so the world populator never creates a boss lair there.
- `Hollow_Outlaws` in `Lvl_Hollow` is an `OutlawCamp` with no `StarterFaction`, so it stays empty.
- `Docs/TDD/14-Lore-Enemies.md` says each lore boss has three phases and five attacks; in code the Pyre-Warden has four phases and the One the Hills Gave Back has four attacks.
- `Enemy_Rootrot_Bear` has no body (no owned pack has a bear).
- Loosing a bow, bolt or sling stone has no clip, only its ground marker. The roots are meshes moved about and need a writhing animation or material.
- Rumours do not read `OriginFaction` or `bRootrotTouched`, quest dialogue does not mention the enemy's power, and there is no on-screen notice when standing changes.
- Bosses, posture and heavy flags are tuned on paper only.
- Weapon offsets in hand were worked out from mesh sizes, not seen in the editor; the crossbow, shield and back boughs are the likeliest to need turning.

---

## Related pages

- [Wildlife and Animals](Wildlife-and-Animals)
- [Combat](Combat)
- [Barrow Dungeons and Treasure](Barrow-Dungeons-and-Treasure)
- [World Map and Terrain](World-Map-and-Terrain)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Quests](Quests): hunt quests
- [Livelihoods and Jobs](Livelihoods-and-Jobs): battles and kill standing
- [Living Chronicle](Living-Chronicle)
- [World and Lore](World-and-Lore): the Rootrot and the ten powers
- [Parties and Chat](Parties-and-Chat): shared kill credit
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)

Source files and docs:
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Enemies/DAEnemyDefinition.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Enemies/DAEnemyCharacter.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Enemies/DAEnemyBrain.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Enemies/DASpawnTable.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Enemies/DAEnemySpawnRegion.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Enemies/DAEnemyPresets.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Private/Enemies/DAEnemyLorePresets.cpp
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Boss/DABossDefinition.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Boss/DABossCharacter.h
- https://github.com/Raio-Core/DA/blob/master/Docs/TDD/14-Lore-Enemies.md
