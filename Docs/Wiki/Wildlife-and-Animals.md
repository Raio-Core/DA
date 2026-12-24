# Wildlife and Animals

Animals in DarkAge come in three kinds. Wild animals (deer, hares, boar, bears, foxes, wolves, wild horses) are server-authoritative enemies with an extra animal brain: they graze in herds, startle, flee, fight back or hunt, and their carcass is butchered for meat, hide, fur, bone, sinew and antler instead of dropping coin. Town animals (`ADAStandingAnimal`) are placed scenery: horses at the rail, pigs in the lane, rats by the midden. Ambient birds are local scenery that each player's machine makes for itself. All of them wear their meshes and clips from one data file, `Content/DarkAge/Data/CreatureLooks.json`, so art can change without code.

The code lives in module `DAEncounters`: the animal rules in `Enemies/` (`DAAnimalBrain.h`, `DAHerdSubsystem.h`, `DAEnemyPresets.h`) and the bodies and birds in `Wildlife/`.

---

## How it plays

1. Out in the open country, at least 500 m from any settlement, lie hunting grounds. Lowland grounds hold deer herds, hares, boar, foxes, sometimes a bear and wolves; upland grounds hold wolf packs, a few deer, foxes and the odd bear; every fourth lowland ground holds a herd of wild horses instead.
2. Deer, hares, foxes and horses graze, wandering within a few metres of their herd's centre. Walk within their startle radius (9 to 22 m depending on the animal) and they bolt away from you, and the alarm spreads to every animal of the same kind within the herd radius.
3. A fleeing animal runs until it is well clear, keeps running for at least 6 seconds, and leans its line towards the herd but never back towards you. Deer and horses outrun a sprinting player; a bow is the answer.
4. Boar and bears ignore you until hurt. Then they fight back (gore and charge, maul and slam) for 10 seconds after each hit, and run once badly wounded (boar below 15% health, bears below 10%).
5. Wolves hunt people like any enemy, with telegraphed bites and lunges.
6. Hit an animal from beyond its startle radius (an archer) and it still treats you as the threat for 10 seconds.
7. When an animal dies it leaves a carcass for 2 to 4 minutes. Press E to butcher it: the yield goes into your bags all at once, or not at all if it does not fit (the carcass waits for you to make room). For the first 15 seconds only the players who helped kill it may butcher it.
8. Each carcass can be butchered once. Animals never drop coin.
9. In towns, standing horses, saddled horses, pigs and rats play idle clips and block your path. They cannot be hurt.
10. Crows fly in, land 15 to 45 m from you, peck and preen, and scatter when you come within 8 m.

---

## Rules and numbers

### Wild animal presets

From `DAEnemyPresets.cpp` (`DAEncounters/Private/Enemies`). Values not listed use the `FDAWildAnimalRules` and `UDAEnemyDefinition` defaults below. "Graze walk" is 35% of `ChaseSpeed` (set in `ADAEnemyCharacter::ThinkAsAnimal`). Distances in metres, speeds in m/s.

| ID | Name | Temperament | Level | Health | Armour | Chase speed | Graze walk | Startle | Flee distance | Flee speed | Herd radius | Graze radius | Carcass |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| `Animal_Deer` | Red Deer | Skittish | 1 | 50 | Leather | 5.0 | 1.75 | 18 | 40 | 8.0 | 25 | 8 | 120 s |
| `Animal_Hare` | Hare | Skittish | 1 | 12 | None | 4.0 | 1.4 | 9 | 20 | 8.5 | loner | 4 | 120 s |
| `Animal_Fox` | Red Fox | Skittish | 1 | 20 | None | 6.0 | 2.1 | 12 | 30 | 9.0 | loner | 8 | 120 s |
| `Animal_Horse` | Wild Horse | Skittish | 2 | 110 | Leather | 3.2 | 1.12 | 22 | 60 | 12.0 | 35 | 12 (step 9 s) | 180 s |
| `Animal_Boar` | Wild Boar | Defensive | 2 | 90 | Leather | 5.2 | 1.82 | 15 | 35 | 7.5 | 15 | 8 | 120 s |
| `Animal_Bear` | Brown Bear | Defensive | 5 | 320 (5% reduction) | Mail | 5.6 | 1.96 | 15 | 35 | 7.5 | loner | 8 | 240 s |
| `Enemy_Wolf` | Wolf | Aggressive | 1 | 45 | Leather | 6.5 | n/a | n/a | n/a | n/a | loner | n/a | 120 s |

Wolves belong to faction `Beasts`; the other animals to `Wildlife`. The horse's comment in code says it never chases: its `ChaseSpeed` only sets the grazing walk, about 1.1 m/s, the pace of its walk clip. Players sprint at about 6 m/s (`FDAWildAnimalRules::FleeSpeed` comment).

Defensive flee thresholds: boar `FleeBelowHealth` 0.15, bear 0.10 (default 0.25). Aggro tweaks: wolf `AggroRadius` 15 m; boar `GiveUpSeconds` 8; bear `GiveUpSeconds` 14 and `LeashRadius` 40 m. Bear `MaxPosture` is 180 (`DAEnemyCombatWeight`); every other animal keeps 100.

### Animal attacks

Every attack is telegraphed: the shape is fixed on the ground when the windup starts and damage lands on whoever is inside it when the windup ends (see [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)). Reach and distances in cm.

| Animal | Attack | Shape | Reach | Damage | Windup | Recover | Cooldown | Target range | Heavy |
|---|---|---|---|---|---|---|---|---|---|
| Wolf | Bite | Cone 70 degrees | 170 | 8 | 0.6 s | 0.6 s | 1.2 s | 0-160 | no |
| Wolf | Lunge | Line, 160 wide | 450 | 11 | 0.8 s | 0.9 s | 4 s | 220-450 | no |
| Deer | Kick | Cone 80 degrees | 150 | 6 | 0.6 s | 0.8 s | 3 s | 0-140 | no |
| Hare | Scratch | Cone 60 degrees | 100 | 2 | 0.6 s | 0.6 s | 3 s | 0-90 | no |
| Fox | Bite | Cone 60 degrees | 120 | 4 | 0.6 s | 0.6 s | 2 s | 0-110 | no |
| Horse | Kick | Cone 80 degrees | 200 | 14 | 0.6 s | 0.9 s | 3 s | 0-190 | no |
| Boar | Gore | Cone 80 degrees | 170 | 12 | 0.7 s | 0.8 s | 1.8 s | 0-160 | no |
| Boar | Charge | Line, 140 wide | 600 | 16 | 0.9 s | 1.2 s | 6 s | 250-600 | yes |
| Bear | Maul | Cone 100 degrees | 220 | 22 | 0.8 s | 1.0 s | 2 s | 0-200 | no |
| Bear | Rear and Slam | Circle | 300 | 30 | 1.2 s | 1.4 s | 7 s | 0-260 | yes |

Skittish animals only use their attack if the animal brain hands over to fighting, which it never does for Skittish temperaments; their attacks exist so a definition is valid (every enemy needs at least one) and for a cornered animal once fighting logic is extended.

### Butchery yields

`FDALootEntry` rolls each line on its own; a line is (item, min to max, chance).

| Animal | Yield |
|---|---|
| Deer | `Item_RawMeat` 3-5, `Item_Hide` 1-2, `Item_Bone` 1-2, `Item_Sinew` 1-2, `Item_Antler` 1-2 at 50% |
| Hare | `Item_RawMeat` 1, `Item_Hide` 1 at 40% |
| Fox | `Item_Fur` 1, `Item_RawMeat` 1 at 50% |
| Horse | `Item_RawMeat` 5-7, `Item_Hide` 2-3, `Item_Bone` 2-3, `Item_Sinew` 1-2 |
| Boar | `Item_RawMeat` 3-4, `Item_Hide` 1, `Item_Bone` 1-2 |
| Bear | `Item_RawMeat` 6-8, `Item_Fur` 1-2, `Item_Bone` 2-3, `Item_Sinew` 1-2 |
| Wolf | `Item_Fur` 1, `Item_RawMeat` 1-2, `Item_Bone` 1-2, `Item_Sinew` 1 at 50% |

Rootrot beasts (the Root-Fed Cur, Grey-Veined Wolf, Rootsick Boar, Black-Leaf Stag and Root-Gnawed Bear) are also animals for butchery, but aggressive and blighted: they yield `Item_BlightedMeat` and `Item_BlightedHide` (see [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)).

### `FDAWildAnimalRules` defaults (`DAAnimalBrain.h`)

| Field | Default | Meaning |
|---|---|---|
| `bIsAnimal` | false | On: the rules apply and the carcass can be butchered |
| `Temperament` | Skittish | `Skittish`, `Defensive`, `Aggressive` |
| `StartleRadius` | 1500 cm | A player this close startles a skittish animal |
| `FleeDistance` | 3500 cm | How far a fleeing animal runs, measured from the threat |
| `FleeSpeed` | 750 cm/s | Running speed |
| `MinFleeSeconds` | 6 s | Keeps running at least this long once startled |
| `GrazeRadius` | 800 cm | Wanders within this of the herd centre or home |
| `GrazeStepSeconds` | 6 s | Time between grazing steps |
| `HerdRadius` | 2500 cm | Same-kind animals within this are one herd; 0 = loner |
| `FleeBelowHealth` | 0.25 | A defensive animal below this share of health stops fighting and runs |
| `ButcheryYield` | empty | `FDALootTable`; coin in it is ignored |
| `CarcassSeconds` | 120 s | Replaces `CorpseSeconds` for animals |

Constants in `FDAAnimalBrain`: `AlarmFreshSeconds` = 4 (how long a herd alarm stays fresh enough to set others running) and `AngerSeconds` = 10 (how long being hurt keeps a defensive animal fighting, and how long the attacker stays the threat). Also from `UDAEnemyDefinition`: `LootExclusiveSeconds` = 15 (the butchery window for helpers) and `MinContributionShare` = 0.1.

Validation (`FDAWildAnimalRules::Validate`): an animal must yield something, every yield line needs an item and a count of at least 1, and `FleeDistance` must be more than half of `StartleRadius` (otherwise the animal would stop inside the radius and bolt again).

### Hunting spawn tables

Built in code (`DAEnemyPresets`), chosen with `StarterTable` on an `ADAEnemySpawnRegion`. Each line keeps between Min and Max alive (rolled once when the region fills) and replaces a death after the respawn time.

| Table (`EDAStarterSpawnTable`) | Function | Lines (min-max, respawn) | Min spacing |
|---|---|---|---|
| `HuntingGrounds` | `CreateHuntingGroundsTable` | Deer 4-6 (180 s), Hare 2-4 (90 s), Boar 1-3 (240 s), Bear 0-1 (900 s), Wolf 0-2 (300 s), Fox 1-2 (180 s) | 3 m |
| `Uplands` | `CreateUplandsTable` | Wolf 2-4 (240 s), Deer 2-4 (240 s), Fox 0-2 (180 s), Bear 0-1 (900 s) | 3 m |
| `WildHerds` | `CreateWildHerdsTable` | Horse 5-8 (600 s), Hare 1-3 (90 s), Fox 0-1 (180 s) | 5 m (horses are nearly three metres long) |
| `Wilds` | `CreateWildsTable` | Wolf 2-3 (90 s), Bandit 2-4 (120 s), Skeleton 1-3 (120 s), Brute 1 (240 s) | 4 m (default) |

### Hunting-ground placement (`scripts/editor/place_wildlife.py`)

| Constant | Value | Meaning |
|---|---|---|
| `REGION_COUNT` | 28 | Hunting grounds placed |
| `REGION_RADIUS` | 4000 cm | Each region's `Radius` (animals roam inside it) |
| `MIN_FROM_SETTLEMENT` | 50,000 cm (500 m) | Wildlife keeps clear of towns |
| `MIN_BETWEEN` | 60,000 cm (600 m) | Between hunting grounds |
| `MAX_SLOPE` | 0.35 | Rise over run; no cliffs |
| `UPLAND_FRACTION` | 0.3 | The highest 30% of candidate ground counts as upland (`Uplands`) |
| `EDGE_MARGIN` | 20,000 cm | Kept clear of the map edge |
| `HERD_EVERY` | 4 | One lowland ground in four is `WildHerds` instead of `HuntingGrounds` |
| `SEED` | 41 | |

Each region is labelled `WL_*` and named after the nearest settlement's region, so hunt quests can find it.

### Town animals (`TOWN_ANIMALS` in `place_wildlife.py`)

Stood in the gaps between each settlement's buildings, on near-level ground (`TOWN_MAX_SLOPE` 0.2), with room (cm) kept around each.

| Settlement | Animals |
|---|---|
| hamlet | 1 `Stand_Horse` (200), 2 `Stand_Pig` (130) |
| village | 2 `Stand_Horse`, 2 `Stand_Pig` |
| town | 2 `Stand_Horse`, 2 `Stand_SaddledHorse`, 2 `Stand_Pig`, 2 `Stand_Rat` (40) |
| hold | 1 `Stand_Horse`, 3 `Stand_SaddledHorse` |
| city | 3 `Stand_Horse`, 3 `Stand_SaddledHorse`, 2 `Stand_Pig`, 4 `Stand_Rat` |

### Ambient birds (`FDAAmbientBirdRules`, Project Settings > DarkAge Wildlife > Ambient Birds)

| Setting | Default |
|---|---|
| `bEnabled` | true |
| `MaxBirds` | 24 around one player |
| `FlockSizeMin` / `FlockSizeMax` | 3 / 7 |
| `SpawnDistanceMin` / `SpawnDistanceMax` | 1500 / 4500 cm |
| `FlockRadius` | 350 cm |
| `DespawnDistance` | 7000 cm |
| `ScareRadius` | 800 cm |
| `GroundedSecondsMin` / `GroundedSecondsMax` | 25 / 70 s |
| `FlySpeed` | 900 cm/s |
| `FlyHeight` | 1800 cm |
| `StrollDistance` | 120 cm |
| `WalkSpeed` | 60 cm/s |
| `CheckInterval` | 2 s |
| `DrawDistance` | 6000 cm |
| `bCastShadows` | false |

---

## How it works

### Animals are enemies with an animal brain

A wild animal is an `ADAEnemyCharacter` whose `UDAEnemyDefinition` has `Animal.bIsAnimal` set (helper `DAEnemyPresetBuilders::MakeAnimal` also zeroes coin and sets the hide's armour class). Everything an enemy has applies: replicated movement and health, its own ability system, the shared damage pipeline, the leash and the spawn region. See [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns) for the enemy side.

Every think (every 0.2 s, `ThinkIntervalSeconds`), `ADAEnemyCharacter::Think` first calls `ThinkAsAnimal`. For non-aggressive animals that builds an `FDAAnimalInput` and asks `FDAAnimalBrain::Think`:

```mermaid
stateDiagram-v2
    [*] --> Grazing
    Grazing --> Fleeing: Skittish and (threat in startle radius,\nfresh herd alarm, or hurt in last 10 s)
    Grazing --> Fighting: Defensive and hurt in last 10 s\nand health above FleeBelowHealth
    Fighting --> Fleeing: Defensive and health at or below FleeBelowHealth
    Fighting --> Grazing: 10 s without being hurt
    Fleeing --> Grazing: no reason to flee and\nMinFleeSeconds passed
```

- Threat: whoever hurt it in the last 10 seconds if they are alive (even from beyond startle range), otherwise the nearest live player within `StartleRadius`.
- Flee point (`PickFleePoint`): straight away from the threat; with a herd, 75% away and 25% towards the herd centre, used only if it still points away. The run is `FleeDistance` minus the distance already between them, at least a quarter of `FleeDistance`. Hurt by someone it can't see, it runs towards home.
- Only a fresh scare (a threat in range or a hit) raises the herd alarm, so an alarm does not echo round the herd for ever.
- Graze point (`PickGrazePoint`): a point in a disc of `GrazeRadius` around the herd centre (or home with no herd), spread evenly over the disc by a square root. The next step comes after `GrazeStepSeconds` x a jitter of 0.75 to 1.25. An animal that strayed more than 4 x `GrazeRadius` + `FleeDistance` from home drifts back home.
- Movement speed: `FleeSpeed` while fleeing, 35% of `ChaseSpeed` while grazing.
- `Fighting` returns false to `Think`, which hands over to the ordinary `FDAEnemyBrain` (chase, telegraphed attacks, leash). Aggressive animals always use the enemy brain.

Seconds in the animal brain are real seconds, like the enemy brain: moment-to-moment behaviour, not world time.

### Herds (`UDAHerdSubsystem`)

A server-only world subsystem (never on a client). Animals register when initialised and unregister on death. Two queries, both by flat distance and only among living animals of the same definition ID:

- `GetHerdCentre(Animal, Radius, OutCentre)`: average position of herd mates in range, if any.
- `RaiseAlarm(Source, Threat, Now, Radius)`: calls `ReceiveHerdAlarm` on each mate in range; returns how many heard.

### Butchering

`ADAEnemyCharacter` implements `IDAInteractable` (the prompt "Butcher <name>" while `IsButcherable()`: an animal, dead, not yet butchered) and `IDAServerInteractable::ServerInteract`:

1. Refuses if not an animal (`InvalidTarget`), not dead or already butchered (`NotAvailable`).
2. During `LootExclusiveSeconds` after death, only the carcass owners (everyone credited with the kill, party members nearby included) may butcher (`NotAvailable` for others).
3. Rolls `Animal.ButcheryYield` with a seed from the spawn seed, frame and ID, skipping unknown items with a warning.
4. All or nothing: `FDAInventory::Exchange` then `CommitServerInventory`; if it doesn't fit, `NoRoom` and the carcass stays.
5. Sets `bButchered` (replicated, so the prompt goes away for everyone) and a 5-second life span.

A dead animal lives for `CarcassSeconds` instead of `CorpseSeconds`.

### Creature bodies (`UDACreatureBodyComponent`)

Every `ADAEnemyCharacter` has one. When the enemy's definition ID is known (on the server at spawn, on clients when the ID replicates) the component looks the ID up in `CreatureLooks.json` and, if the character's mesh is still empty (a Blueprint subclass with its own look always wins), it:

- picks one of the creature's looks by weight from a replicated `LookSeed` (made from the spawn seed), so a deer is a stag or a doe on every machine alike;
- sets mesh, per-slot materials, mesh height and yaw, scale and capsule size, on every machine (the server needs the capsule and bones);
- caches the mesh offset so network smoothing on other machines puts the body back in place;
- sets the movement's `MaxAcceleration`, `BrakingDecelerationWalking` and `RotationRate` from the look, so animals ease into a run, slow to a stop and curve round;
- where there is a screen (not on a dedicated server), plays clips through `UDALocomotionAnimInstance` (shared with NPCs): a random idle while still (a new one each time one ends), walk or run above the idle threshold (12 cm/s in `UDALocomotionAnimInstance::IdleSpeedThreshold`), played at speed / `WalkAnimSpeed` (or `RunAnimSpeed`), clamped to `MinAnimPlayRate` 0.6 .. `MaxAnimPlayRate` 1.8, with a random start so herds don't move in step; idles cross-fade (`BlendTime` 0.3 s) and speed is smoothed (`SpeedSmoothing` 5);
- plays an attack clip when an attack's telegraph starts (by attack name, `"*"` for any), unless the attack has its own montage;
- plays the death clip on death instead of the ragdoll (no clip = ragdoll).

`bNeedsMaterials` on a look means "don't wear this unless every entry in `Materials` loads". It keeps the wild horses' borrowed zebra body hidden until their coat materials exist.

Clips whose skeleton is not linked to the body's are skipped and logged once.

### Horses

The Dark Medieval Megapack's two horses (plain and saddled) each have one clip, and it only moves the head, ears and tail. So horses come in two kinds:

- **Wild horses** (`Animal_Horse`) walk, graze and gallop. They wear the African Animals pack's zebra body, the only owned horse-shaped mesh with walk, gallop and death clips, under a plain coat: dun (weight 3), bay (2), grey (1). `WalkAnimSpeed` 102 and `RunAnimSpeed` 1235 are measured from the pack's root-motion clips. Capsule 50 x 90 cm, acceleration 600, braking 500, turn rate 160.
- **Town horses** (`Stand_Horse`, `Stand_SaddledHorse`) are the Megapack's own, standing still.

The coats are made by `scripts/editor/build_horse_coats.py`, which builds `M_HorseCoat` and one `MI_HorseCoat_<name>` per row in `/Game/DarkAge/Materials/Horses`. The material keeps the zebra's normal, roughness and mane cut-out but replaces its colour; a `MARKINGS` amount lets a little of the pattern through so hooves and muzzle stay darker and a dun keeps faint leg bars.

| Coat | Colour (linear RGB) | Markings |
|---|---|---|
| Dun | (0.42, 0.27, 0.13) | 0.30 |
| Bay | (0.16, 0.06, 0.025) | 0.20 |
| Grey | (0.36, 0.35, 0.33) | 0.15 |

Horses cannot be ridden. Riding is a separate feature that needs the Megapack horse to walk, either from a horse animation pack or by retargeting the zebra clips onto its skeleton with an IK Retargeter.

### Town animals (`ADAStandingAnimal`)

Place it at ground level and set `CreatureId` (default `Stand_Horse`). It has a capsule `Blocker` and a skeletal `Body`. No tick, no health (`SetCanBeDamaged(false)`), no brain, not replicated (it is in the level, so every machine has its own). At begin play, if `bCreatureLooksEnabled`:

- picks a look with a seed hashed from its rounded X and Y, so every machine picks the same look without a word on the network;
- dresses the body on every machine, the server too (without the pack nobody should bump into something unseen);
- if the look has a capsule, sizes the blocker (radius, half height = max(radius, half height)) and turns on collision that blocks pawns only; rats have no capsule;
- on a machine with a screen, applies the performance settings and plays the look's idle clips through `UDALocomotionAnimInstance` (walk and run cleared).

Town animals are not tied to the farm simulation's pens; farm pigs are still only numbers (see [Farms and Food](Farms-and-Food)).

### Ambient birds (`UDAAmbientWildlifeSubsystem`, `ADAAmbientBird`)

A tickable world subsystem created only in game worlds that are not a dedicated server; each player sees their own birds. Birds are not replicated, have no collision, and move along an arc without physics.

- Every `CheckInterval` it removes flocks beyond `DespawnDistance` and adds flocks near the local pawn while under `MaxBirds`: a flock of `FlockSizeMin`..`FlockSizeMax` flies in from one side and lands `SpawnDistanceMin`..`SpawnDistanceMax` away, birds `FlockRadius` apart, on traced ground.
- Grounded birds play idles, stroll `StrollDistance` at `WalkSpeed`, and tick five times a second (tick interval 0.2 s); flying birds tick every frame and switch between fly and glide clips.
- A pawn within `ScareRadius` makes the whole flock take off away from it; half the time it lands again further off, otherwise it leaves.
- A grounded flock moves on by itself after `GroundedSecondsMin`..`GroundedSecondsMax`.
- Bird kinds are the `Birds` list in `CreatureLooks.json` (`FDABirdLookJson`: `Id`, `Weight`, `Mesh`, `IdleAnims`, `WalkAnim`, `TakeOffAnim`, `FlyAnim`, `GlideAnim`, `LandAnim`, `MeshYaw`, `Scale`). Shipped: `Crow`, from the Animal Variety Pack, with five idle entries (look around, scratch wing, stretch wings, eat twice).

### Hunting and quests

When a region's job board refills, hunt quests pick their targets from nearby `ADAEnemySpawnRegion`s (`GetEnemyIds`): regions named for the town always count, otherwise those within `NearbyHostileRadiusCm` (400 m) of the town, at most `MaxHuntKinds` (4) kinds, never bosses and never shy or defensive animals. Wolves count; deer and boar do not. Kills count for any listed enemy. See [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns).

---

## Server authority and replication

| What | Where it is decided | What clients get |
|---|---|---|
| Grazing, flight, herd alarm, fighting | Server (`ThinkAsAnimal`, `FDAAnimalBrain`, `UDAHerdSubsystem`) | Replicated movement |
| Damage, death | Server, through the shared combat path | Replicated health, death multicast |
| Butchery | Server `ServerInteract`; client only sends "I use this" through `UDAInteractionComponent` | `bButchered` |
| Look choice | Server picks `LookSeed` from the spawn seed | `LookSeed` and `DefinitionId` replicate; each client dresses the body itself |
| Clips | Each client with a screen | nothing sent |
| Town animals | Every machine from the level | nothing sent |
| Birds | Each client | nothing sent |

---

## Data assets, settings and content

### Project Settings > Game > DarkAge Wildlife (`UDAWildlifeSettings`)

| Setting | Default | Notes |
|---|---|---|
| `bCreatureLooksEnabled` | true | Give animals (and any enemy without a Blueprint look) the mesh and clips from `CreatureLooks.json` |
| `Performance.bUpdateRateOptimizations` | true | Distant animals animate at a lower rate |
| `Performance.bOnlyAnimateWhenSeen` | true | Skip bone updates for animals no camera sees |
| `Performance.DrawDistance` | 9000 cm | 0 = no limit |
| `Performance.MinLOD` | 0 | Finest detail level allowed |
| `Performance.bCastShadows` | true | |
| `Performance.bFixedBounds` | true | Use the mesh's fixed bounds |
| `Birds` | see the bird table | |

AI cost is the enemy brain's think interval (`ThinkIntervalSeconds`, 0.2 s).

### `Content/DarkAge/Data/CreatureLooks.json`

Top level: `Creatures` (array of `{Id, Looks}`) and `Birds`. `Id` is an enemy definition ID or an `ADAStandingAnimal` `CreatureId`. Each look (`FDACreatureLookJson`):

| Field | Default | Meaning |
|---|---|---|
| `Weight` | 1 | Pick weight among the creature's looks; 0 = never |
| `Mesh` | | Skeletal body; may be empty when `Props` make the whole body |
| `Outfit` | | Clothes on the same skeleton (people) |
| `Props` | | Static meshes on a bone (people, roots) |
| `Materials` | | Per slot; empty entry keeps the mesh's own |
| `bNeedsMaterials` | false | Don't wear the look unless all `Materials` load |
| `IdleAnims`, `WalkAnim`, `RunAnim` | | Clips |
| `WalkAnimSpeed` / `RunAnimSpeed` | 150 / 600 | Speeds the clips were made at |
| `AttackAnims` | | Attack name to clip; `"*"` = any |
| `DeathAnim` | | Empty = ragdoll |
| `MeshHeight` / `MeshYaw` | -60 / -90 | Mesh placement in the capsule |
| `Scale` | 1 | |
| `CapsuleRadius` / `CapsuleHalfHeight` | 0 / 0 | 0 = keep the character's |
| `Acceleration` / `Braking` / `TurnRate` | 500 / 600 / 240 | Movement feel |

Shipped animal looks:

| ID | Looks (weight) | Pack | Notes |
|---|---|---|---|
| `Animal_Deer` | stag (1), doe (2) | Animal Variety Pack | capsule 45 x 75, run 800, 5 idles, death clip |
| `Enemy_Wolf` | 1 | Animal Variety Pack | capsule 40 x 45, run 650, Bite and Lunge clips |
| `Animal_Fox` | 1 | Animal Variety Pack | capsule 28 x 28 |
| `Animal_Boar` | 1 (the farm pig) | Animal Variety Pack | Gore and Charge clips |
| `Animal_Horse` | dun (3), bay (2), grey (1) | African Animals zebra body | `bNeedsMaterials` |
| `Stand_Horse`, `Stand_SaddledHorse` | 1 each | Dark Medieval Megapack | capsule 50 x 90, yaw 180 |
| `Stand_Pig` | 1 | Animal Variety Pack | capsule 40 x 40 |
| `Stand_Rat` | 1 | Dark Medieval Megapack | half size (the mesh is 25 cm tall), no capsule |

`Animal_Hare`, `Animal_Bear` and `Enemy_Rootrot_Bear` have no entry (no owned pack has a hare or bear model) and keep the plain capsule.

### The packs

The packs are licensed and git-ignored; each machine copies them into `Content` (copies skip files already there). The Animal Variety Pack goes to `/Game/AnimalVarietyPack`. The zebra must sit at `Content/AfricanAnimalsPack/Zebra` (the copy under `Content/DarkAge/Characters` can't be used, because its files refer to each other by the first path). Horse and rat meshes, materials and textures come from the Dark Medieval Megapack under `Content/DarkMedieval`. After copying, run `build_horse_coats.py` (editor closed) and commit the four material files it makes (they are ours and hold no pack textures). `Docs/TDD/14-Wildlife.md` lists the exact copy commands.

---

## Saving

Nothing about animals is saved. Spawn regions refill from their tables when the server starts; carcasses, herds and birds are transient.

---

## Console and admin commands

| Command | What it does |
|---|---|
| `da spawn <enemy id> [count]` (alias `summonenemy`, Developer) | Spawns animals or enemies where you look; leaves off prefixes, so `da spawn deer` finds `Animal_Deer`. `da spawn Animal_Horse 5` makes a herd |
| `da enemies [filter]` (alias `animals`) | Lists enemy and animal IDs |
| `da despawn [target \| <radius m> \| spawned]` (alias `remove`) | Removes enemies and animals without loot |

See [Admin Suite and Debugging](Admin-Suite-and-Debugging).

---

## Tests

Filter `DA.` (with the dot).

| Test | Covers |
|---|---|
| `DA.Encounters.Animals.SkittishFleesAwayAndWarnsHerd` | Skittish flight and the alarm |
| `DA.Encounters.Animals.DefensiveFightsWhenHurtFleesWhenBeaten` | Defensive temperament |
| `DA.Encounters.Animals.HerdAlarmSetsOthersRunning` | Herd alarm propagation |
| `DA.Encounters.Animals.GrazeAndFleePoints` | `PickGrazePoint`, `PickFleePoint` |
| `DA.Encounters.Animals.PresetsAreHuntable` | Every animal preset is valid and yields something (fox and horse included) |
| `DA.Encounters.Wildlife.LooksParse` | `CreatureLooks.json` parsing |
| `DA.Encounters.Wildlife.LooksPick` | Weighted, seeded look choice |
| `DA.Encounters.Wildlife.LooksOutfitAndProps` | Outfit and prop fields |
| `DA.Encounters.Wildlife.EveryPresetHasALook` | Presets and looks match up |
| `DA.Encounters.Wildlife.HuntingTables` | The hunting, uplands and wild-herd tables |
| `DA.Encounters.Wildlife.ShippedLooks` | The real JSON file; needs no pack |

---

## Known gaps and open work

- No hare or bear model in the owned packs (`Animal_Hare`, `Animal_Bear` and the Rootrot bear show a plain capsule). The African Animals pack's crocodile, elephant, hippo, lion and rhino are unused.
- Wild horses have the zebra's short upright mane and tufted tail. Horses cannot be ridden.
- The boar wears the farm pig; its dirty material variant could go in `Materials` once slot order is checked in the editor.
- Skittish animals never fight back, even when cornered.
- Birds don't avoid water or roofs, and ignore time of day and weather.
- Town animals are not linked to farm livestock.
- Animal and enemy looks were placed from mesh sizes; `MeshHeight`, `MeshYaw` and the walk and run speeds need checking in play (feet on the ground, facing forward, not sliding).

---

## Related pages

- [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)
- [World Map and Terrain](World-Map-and-Terrain)
- [World Time and Weather](World-Time-and-Weather)
- [Combat](Combat)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Quests](Quests): hunt quests
- [Farms and Food](Farms-and-Food)
- [NPC Bodies and Animation](NPC-Bodies-and-Animation): the shared locomotion anim instance
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)

Source files and docs:
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Enemies/DAAnimalBrain.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Enemies/DAHerdSubsystem.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Private/Enemies/DAEnemyPresets.cpp
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Wildlife/DACreatureLooks.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Wildlife/DACreatureBodyComponent.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Wildlife/DAStandingAnimal.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Wildlife/DAAmbientWildlifeSubsystem.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Wildlife/DAWildlifeSettings.h
- https://github.com/Raio-Core/DA/blob/master/Content/DarkAge/Data/CreatureLooks.json
- https://github.com/Raio-Core/DA/blob/master/Docs/TDD/14-Wildlife.md
