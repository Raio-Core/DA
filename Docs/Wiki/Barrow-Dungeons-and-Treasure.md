# Barrow Dungeons and Treasure

Two related systems put old graves and buried wealth into the Sundered Reach. The barrow dungeon kit (module `DAEncounters`) builds underground barrows of chambers, crypts with burial niches, vaulted corridors and stairs from a modular dungeon pack, either generated from a seed (`FDADungeonPlanner`) or laid out by hand, inside a placeable actor, `ADADungeon`. Treasure sites (module `DAGameplay`) are things shut that a skilled hand can open with a d20 check: barrow chests (Lockpicking) and buried parish bells (Mining), holding grave goods and bell metal, never coin and never finished weapons or armour, with what has been emptied saved in the world checkpoint.

The two are not yet joined: the kit places markers for enemies, treasure and the boss but puts nothing there, and the chests and bells stand in the open country.

---

## How it plays

### Barrows

1. A barrow is a run of rooms on a 4 m grid: an entrance chamber, rooms on the main way that are plain chambers or crypts, flights of stairs going down a storey at a time, dead-end crypts off the main way, and a large crypt at the end.
2. Crypts have burial niches in every wall with solid rock behind, some holding skeletons or coffins; plain crypts may have a stone coffin in the middle. Big rooms have pillars. Corridors are barrel-vaulted. Torches burn on every few walls, braziers stand in the boss room's corners, and rubble and bones lie in corners.
3. A generated barrow has no way out until a gate is placed, unless its rules leave an open doorway in the first room.
4. On a machine without the dungeon pack every piece is a grey box of the same size, and the barrow can still be walked.

### Chests and bells

1. A barrow chest stands in the open country, at least 300 m from any settlement. Look at it and the prompt reads "Pick the lock (needs 14 on the die and your skill)".
2. Press E: the server rolls a d20 plus your Lockpicking modifier against 14. The result appears in a notice. Each try trains the skill (activity `Check.Lockpick`).
3. On success the contents are rolled once and go into your bags all at once. If they don't fit, the chest stays open with its contents waiting ("Take what is in the chest") for you or anyone else to come back for.
4. A chest refills 4 real hours after it is emptied, even while the server is down.
5. A buried bell lies in the fields just outside a settlement. "Dig up <bell name> (needs 11 on the die and your skill)": a d20 plus your Mining modifier against 11 (activity `Gather.Rock`). A bell is dug up once, for good.
6. You may try again after 5 seconds at a chest or 4 seconds at a bell.
7. A dowsing rod can point at a chest or bell that is not empty.

---

## Rules and numbers

### Grid and kit constants (`FDADungeonKit`, `DADungeonKit.h`)

| Constant | Value |
|---|---|
| `CellSize` | 400 cm (4 m) |
| `StoreyHeight` | 400 cm |
| `VaultHeight` | 200 cm (vaults, ledges and arches start this high) |
| `MaxRooms` | 64 |
| `MaxRoomSize` | 8 cells a side |

Pivots and facing, measured from the pack's files and its example map (local space, cm):

| Pieces | Extent |
|---|---|
| `Wall`, `CryptWall`, `DoorWall`, `ArchWall`, `VaultLedge` | along Y from -400 to 0, seen from +X |
| `Ceiling`, `Vault` | X 0 to 400, Y -400 to 0; the vault runs along X |
| `Stairs` | X -400 to 0, Y -400 to 0, climbing 200 towards -X |
| everything else | pivot in the middle of its base |
| `WallTorch` | in the wall, sticking out along +Y |

Another pack's pieces must match these to be used.

### Layout (`FDADungeonLayout`, `DADungeonTypes.h`)

| Struct | Fields |
|---|---|
| `FDADungeonRoom` | `Kind` (`Chamber`, `Corridor`, `Stairs`, `Crypt`), `Cell` (lowest X and Y corner, and storey: 0 at the actor, -1 below), `Size` (default 3 x 3; ignored for stairs), `Turn` (0 = +X, 1 = +Y, 2 = -X, 3 = -Y; used by corridors and stairs) |
| `FDADungeonDoor` | `Cell`, `Side` (0 = +X ... 3 = -Y), `bArch` (a cell-wide arch instead of a doorway) |
| `FDADungeonMarker` | `Kind` (`Entrance`, `Enemies`, `Treasure`, `Boss`), `Room` (index; the marker is the middle of that room's floor) |
| `FDADungeonLayout` | `Rooms`, `Doors`, `Markers`, `DressingSeed` (default 1) |

| Room kind | Notes |
|---|---|
| `Chamber` | Plain walls. Pillars from 4 by 4 cells |
| `Crypt` | Burial niches in every wall with solid rock behind it |
| `Corridor` | One cell wide, vaulted, along `Turn` |
| `Stairs` | Two cells long, one storey down along `Turn`. `Cell` is the top end. Doors only at the two ends |

Layout rules (`FDADungeonKit::Validate` returns the first broken one as `EDADungeonLayoutResult`):

| Result | Meaning |
|---|---|
| `Ok` | Can be built |
| `NoRooms` | No rooms |
| `TooManyRooms` | More than 64 |
| `BadRoomSize` | A room smaller than 1 or larger than 8 cells a side |
| `RoomsOverlap` | Two rooms share a column. Rooms never sit above each other, even on different storeys |
| `BadDoor` | A door outside every room, two doors in one place, or a door stairs cannot have |
| `BadMarker` | A marker on a room that does not exist |
| `StoreysDiffer` | A door between rooms on different storeys |
| `NotConnected` | Some room cannot be reached from the first one |

A door with no room behind it leads out of the dungeon. A layout that breaks a rule is not built, and the log says which rule.

### Generator rules (`FDADungeonRules`, `DADungeonPlanner.h`)

| Field | Default | Range | Meaning |
|---|---|---|---|
| `MainRooms` | 6 | 2-16 | Rooms from the entrance to the last crypt, both included |
| `SideRooms` | 3 | 0-8 | Dead-end crypts off the main way, each with a Treasure marker |
| `StairFlights` | 2 | 0-8 | Flights down on the main way, one storey each, at most one between two rooms |
| `MaxCorridor` | 3 | 1-8 | Longest corridor, in 4 m cells |
| `MinRoomSize` / `MaxRoomSize` | 2 / 4 | 1-8 | Cells along each side of a main-way room |
| `BossRoomSize` | 5 | 1-8 | Cells along each side of the last room |
| `MaxSideRoomSize` | 3 | 1-8 | Cells along each side of a side room, at most |
| `CryptChance` | 50% | 0-100 | Chance a main-way room is a crypt; the last is always a crypt |
| `bOpenEntrance` | false | | Leave a doorway in the first room's back wall (from -X) that leads out |

What `FDADungeonPlanner::Plan(Seed, Rules)` does:

1. The first room is a 3 x 3 chamber at cell (0, 0, 0) with the `Entrance` marker. With `bOpenEntrance`, a door on its -X side at cell (0, 1) and three cells in front of it kept clear.
2. For each next main-way room: whether this step goes down a flight is spread evenly over the steps; the last room is a crypt of `BossRoomSize` with the `Boss` marker; the others are crypts at `CryptChance` or chambers, sized between min and max, with an `Enemies` marker.
3. Each room is attached through a corridor (up to `MaxCorridor` cells) or stairs, out through a random cell on a side of a base room and in through a random cell of the new room, with a clear cell all round the new room to keep rock between rooms, deep enough for niches on both sides. It tries up to 200 times per room, and after 30 tries from the last room the main way may carry on from any earlier one.
4. Side rooms are crypts up to `MaxSideRoomSize` with a `Treasure` marker.
5. `DressingSeed` is set to the seed. The same seed and rules always give the same layout.

### Dressing (`FDADungeonDressing`)

| Field | Default | Meaning |
|---|---|---|
| `WallsPerTorch` | 3 | A torch on every so many walls of a room or corridor; 1 = every wall, 0 = none; up to 50 |
| `TorchBrightness` | 1.0 | Times the brightness in Project Settings; 0 = torches and braziers give no light |
| `bStairTorches` | true | A torch on each half of a flight |
| `bBossBraziers` | true | Braziers in the corners of rooms with a Boss marker |
| `bVaultedCorridors` | true | Off = flat ceilings |
| `bPillars` | true | Pillars in rooms of 4 by 4 cells and up |
| `bBurialNiches` | true | Off = crypts have plain walls |
| `bFloorCoffins` | true | A coffin in the middle of crypts without an Entrance, Treasure or Boss marker |
| `NicheSkeletonChance` | 60% | Per burial niche |
| `NicheCoffinChance` | 20% | Per niche; niches with neither stay empty |
| `CornerRubbleChance` | 33% | Per room corner |
| `CornerSkeletonChance` | 17% | Per room corner |

Which bones, coffins and rubble come up is decided by the layout's `DressingSeed`, so server and clients agree.

### Pieces and default meshes (`EDADungeonPiece`, `UDADungeonSettings`)

Default `BarrowMeshes`, all under `/Game/Dungeon_Modular_V1/Meshes/`:

| Piece | Mesh | Solid |
|---|---|---|
| `Floor` | `SM_Floor_Flagstone_01` | yes |
| `Ceiling` | `SM_Ceiling_01` | yes |
| `Wall` | `SM_Wall_Stone_01_Sml` | yes |
| `CryptWall` (two niches one above the other, cut 110 cm into the rock) | `SM_Wall_Stone_Crypt_01_Sml` | yes |
| `DoorWall` (wall with a doorway hole) | `SM_Wall_Doorway_Smooth_01` | yes |
| `DoorSurround` | `SM_Doorway_Smooth_01` | yes |
| `ArchWall` (upper half with an arch; the way through is as wide as the cell) | `SM_Wall_Stone_01_Arch_Sml` | yes |
| `ArchRib` | `SM_Arch_Brick_01_Sml` | yes |
| `Vault` (barrel vault over one corridor cell) | `SM_Ceiling_Arch_Brick_01_1Way_Sml` | yes |
| `VaultLedge` (closes the gap beside a vault) | `SM_Ceiling_Arch_Border_01` | yes |
| `Stairs` (half a storey over one cell) | `SM_Stairs_01_Sml` | yes |
| `Pillar` | `SM_Pillar_02` | yes |
| `WallTorch` | `SM_Torch_Sconce_01` | no |
| `Brazier` | `SM_StandingBrazier_01` | yes |
| `Coffin` | `SM_StoneCoffin_01` | yes |
| `SkeletonLying` | `SM_Skeleton_Pose_01` | no |
| `SkeletonSprawled` | `SM_Skeleton_Pose_02` | no |
| `SkeletonSitting` | `SM_Skeleton_Pose_03` | no |
| `Rubble` | `SM_Ruble_Pile_01` | no |

"Solid" pieces block everything and affect navigation; the small ones nobody should trip over (torches, skeletons, rubble) have no collision.

### Torch light (Project Settings > Game > DarkAge Dungeons)

| Setting | Default |
|---|---|
| `TorchColor` | (1.0, 0.5, 0.18) |
| `TorchBrightness` | 25 cd |
| `TorchReach` | 1000 cm |
| `TorchDrawDistance` | 6000 cm (fades over the last 20%) |

Torch and brazier lights are point lights without shadows, at each piece's flame point (`FDADungeonKit::GetFlame`).

### Treasure sites (`ADATreasureSite`, `DATreasureSite.h`)

| Property | Base default | `ADABarrowChest` | `ADABuriedBell` |
|---|---|---|---|
| `DifficultyClass` | 12 (1 to 35) | 14 | 11 |
| `SkillId` | None (luck alone) | `Skill_Lockpicking` | `Skill_Mining` |
| `TrainsActivity` | None | `Check.Lockpick` | `Gather.Rock` |
| `RequiredItemId` | None (bare hands) | None | None |
| `PerPlayerCooldownSeconds` | 5 s (at least 0.5) | 5 s | 4 s |
| `RefillSeconds` | 0 (once, for good) | 14,400 s (4 hours) | 0 |
| `bCanBeDowsed` | true | true | true |
| Placeholder mesh | | `/Engine/BasicShapes/Cube` | `/Engine/BasicShapes/Sphere` |
| Closed prompt | | "Pick the lock" | "Dig up <BellName>" |
| Open prompt | | "Take what is in the chest" | "Take the metal of <BellName>" |
| Check name | | "Lockpicking" | "Digging" |

Default contents (`FDATreasureItem`: item, min, max, chance 0..1):

| Site | Contents |
|---|---|
| Barrow chest | `Item_CopperIngot` 1-3; `Item_StrungAmberBeads` 1 at 50%; `Item_CarvedBoneComb` 1 at 35%; `Item_SilverMountedHornCup` 1 at 15% |
| Buried bell | `Item_CopperIngot` 4-6; `Item_TinIngot` 1-2; `Item_CarvedPrayerBeads` 1 at 50% (bell metal is copper and tin) |

`ADABuriedBell` also has `BellName` (default "Old Parish Bell") and `InscriptionText` (default "Cast in peace, buried before the Sundering."), read with `GetBellName` and `GetInscriptionText`.

The roll: `FDASkillChecks::ModifierFor(Player, SkillId)` + d20 against `DifficultyClass`, through `UDADiceSubsystem::RollD20` (normal mode). For a chest the roll goes through `FDADndWorldLogic::TryPickLock`: a natural 20 never uses up a pick, a natural 1 breaks one, and an ordinary success uses one up; a failure does not. With `RequiredItemId` set, a used or broken pick is removed from the bags.

### Placement (`scripts/editor/place_chests_and_bells.py`)

| Constant | Value | Meaning |
|---|---|---|
| `CHEST_COUNT` | 24 | Chests (labels `TR_Chest_01` ...) |
| `CHEST_FROM_TOWN` | 30,000 cm (300 m) | From any settlement |
| `CHEST_BETWEEN` | 40,000 cm (400 m) | Between chests |
| `CHEST_SLOPE` | 0.30 | Rise over run |
| `BELL_COUNT` | 14 | Bells (labels `TR_Bell_<site id>`), each just outside a settlement |
| `BELL_FROM_EDGE` | 3,000 to 15,000 cm | Outside the houses |
| `BELL_SLOPE` | 0.20 | |
| `TOWN_RADIUS` | hamlet 3,500, village 5,500, town 8,500, hold 6,500, city 11,000 cm | How far the houses reach, by kind |
| `MIN_FROM_ROAD` | 2,500 cm | |
| `EDGE_MARGIN` | 20,000 cm | From the map edge |
| `SEED` | 84 | |
| `CHEST_SHAPE` | engine cube scaled (1.0, 0.6, 0.6), sunk 5 cm | |
| `BELL_SHAPE` | engine sphere scaled (1.6, 1.6, 0.8), sunk 40 cm | |

Bell names, given in turn: Old Marget, The Drowned Tongue, Saint Osyth's Bell, Black Harry, The Widow, Evensong, Great Aldith, The Hearth Bell, Little Wulf, The Harvest Bell, Sorrow, Old Bede, The Ferry Bell, Long Edith.

The script uses the water file and the starting-town exclusions when they exist, removes only its own `TR_` actors before placing, and can print the plan without Unreal (`python place_chests_and_bells.py --plan [project folder]`). New actors get new save IDs, so after a re-run every chest is full and every bell is back in the ground. Run it after `place_settlements.py` and whenever the terrain or settlements change. Difficulty, contents and refill times are properties of each placed actor (category Treasure).

---

## How it works

### Barrow classes

| Class or struct | File (`Source/DAEncounters`) | Role |
|---|---|---|
| `FDADungeonLayout` and its parts | `Public/Dungeon/DADungeonTypes.h` | Rooms, doors and markers on a grid |
| `FDADungeonKit` | `Public/Dungeon/DADungeonKit.h` | Checks a layout and turns it into mesh placements. Pure data, no world, no assets |
| `FDADungeonPlanner`, `FDADungeonRules` | `Public/Dungeon/DADungeonPlanner.h` | Seeded generator |
| `ADADungeon` | `Public/Dungeon/DADungeon.h` | The actor in the world |
| `UDADungeonSettings`, `FDADungeonMesh` | `Public/Dungeon/DADungeonSettings.h` | Meshes and torch light |

`FDADungeonKit::Assemble(Layout, Dressing)` returns every mesh placement (`FDADungeonPlacement`: piece and transform relative to the dungeon), always in the same order for the same layout, or nothing if the layout fails validation. `RoomMiddle` gives the middle of a room's floor (the top step for stairs). `GetPlaceholder` gives boxes of the same size and place as each mesh, for machines without the pack.

### `ADADungeon`

The actor's origin is the lowest X and Y corner of cell (0, 0), at floor height. It replicates (net update 2 per second, minimum 0.5; net cull distance 600 m, farther than any dungeon is wide, so nobody inside loses the floor).

| Property | Default | Notes |
|---|---|---|
| `bAutoLayout` | true | On: lays itself out from `Seed` and `Rules`. Off: built by hand from `Layout`. Switching off keeps the last automatic layout to edit; switching back on overwrites it |
| `Seed` | 1 | Automatic only |
| `Rules` (`FDADungeonRules`) | defaults above | Automatic only |
| `Layout` (`FDADungeonLayout`) | | Greyed out while automatic. Replicated |
| `Dressing` (`FDADungeonDressing`) | defaults above | Both kinds. Replicated |
| `MeshOverrides` (`TArray<FDADungeonMesh>`) | empty | Other meshes for this dungeon only; must fit the kit's sizes. Replicated |

| Function | Where | What it does |
|---|---|---|
| `SpawnGenerated(World, Transform, Seed, Rules)` | server, static | Spawns a generated barrow |
| `SetLayout(NewLayout)` | server (BlueprintAuthorityOnly) | Replaces the layout and switches auto off; a layout `Validate` refuses changes nothing; returns the result |
| `Regenerate(NewSeed)` | server | Lays out again from a seed with its own rules, switches auto on |
| `TryAnotherSeed()` | editor button (CallInEditor) | Rolls a new seed; does nothing for a hand-built dungeon |
| `GetMarkerLocations(Kind)` | any | World positions on the floor for spawners, chests, bosses and gates |

Building (`Rebuild`): clears, validates (logging the rule if refused), assembles, groups placements by piece and adds them to one instanced static mesh component per piece. A piece whose mesh can't load (per-dungeon override first, then settings) becomes grey boxes, solid or walk-through to match the piece, and the log counts how many kinds are boxes. A dedicated server builds only solid pieces (for collision) and no lights. Machines that draw add torch lights. A client waits for the server's layout; placed dungeons load with theirs. When several replicated properties arrive together the rebuild runs once, after the notifies.

For a reusable kind of dungeon, make a Blueprint of `ADADungeon` and set its defaults. Blueprints can also call `Regenerate` and `SetLayout` on the server. A level with a dungeon needs a nav mesh volume around it for enemies.

### Treasure classes

| Class or struct | File (`Source/DAGameplay`) | Role |
|---|---|---|
| `ADATreasureSite` (abstract) | `Public/World/DATreasureSite.h` | Shared rules: check, contents, waiting items, refill, save ID. Implements `IDAInteractable`, `IDAServerInteractable`, `IDADowsable` |
| `ADABarrowChest` | `Public/Loot/DABarrowChest.h` | Lockpicking chest ("DA Barrow Chest") |
| `ADABuriedBell` | `Public/World/DABuriedBell.h` | Mining dig ("DA Buried Bell") |
| `EDATreasureState`, `FDATreasureItem`, `FDATreasureLogic`, `FDATreasureLedger` | `Public/World/DATreasureTypes.h` | State, content lines, roll, saved ledger |
| `UDATreasureSubsystem` | `Public/World/DATreasureSubsystem.h` | Remembers on the server which sites are empty; the `DATreasures` world section |

States (`EDATreasureState`): `Closed` (locked or still in the ground), `Open` (opened, contents waiting for room), `Empty` (taken).

`ServerInteract` on a closed site:

1. Refuses on a client or without an inventory (`InvalidTarget`); `Empty` returns `NotAvailable`; `Open` goes straight to giving the contents.
2. `TooFrequent` if this player tried within `PerPlayerCooldownSeconds`.
3. `MissingRequirement` if `RequiredItemId` is set and not carried.
4. Rolls (seeded from the actor name, an attempt counter and the frame), removes a spent tool, records the try for skill training (`FDASkillChecks::RecordTry`), and sends the player a notice describing the roll.
5. `CheckFailed` on failure.
6. On success rolls the contents once (`FDATreasureLogic::RollContents`, each line in order), dropping any line that is not a known item or is a weapon (`bIsWeapon`) or armour (`ArmourClass` not None), with a warning. The state becomes `Open`.
7. Gives the waiting items all or nothing (`Exchange` then `CommitServerInventory`); `NoRoom` leaves them waiting. When taken, the state becomes `Empty`, the subsystem is told (`NoteEmptied`), and if `RefillSeconds` > 0 a refill timer starts, after which the state returns to `Closed` and per-player cooldowns reset.

### Save IDs

A site placed in the editor gets an `FGuid` (`SiteGuid`) in `OnConstruction`; a copy pasted in the editor gets a new one (`PostDuplicate` with a normal duplicate), while a PIE copy of the level keeps the same. `GetSiteId` returns `Treasure_<guid digits>`, or None for a site spawned while playing, which is not saved.

---

## Server authority and replication

| What | Authority | Replication |
|---|---|---|
| Barrow layout | Server (or the level) | `Layout`, `Dressing`, `MeshOverrides`; every machine builds the same meshes and collision |
| Barrow meshes and collision | Built on every machine | Not sent. Server and clients must all have the pack or all lack it, because both build the collision |
| Treasure check, contents, refills | Server only | `State` (`OnRep_State` fires the Blueprint event `OnTreasureStateChanged` for lids, dug-up bells and sounds); net update 1 per second |
| Client input | `UDAInteractionComponent` request only | |

---

## Data assets, settings and content

- Project Settings > Game > DarkAge Dungeons (`UDADungeonSettings`): `BarrowMeshes` (one row per piece), `TorchColor`, `TorchBrightness`, `TorchReach`, `TorchDrawDistance`.
- The Modular Dungeon Collection is purchased and not in git: copy its `Content/Dungeon_Modular_V1` folder to `Content/Dungeon_Modular_V1` on each machine with the editor closed. Its meshes are only named in settings, so a packaged build leaves them out until `/Game/Dungeon_Modular_V1/Meshes` is added under Project Settings > Packaging > Additional Asset Directories to Cook.
- Treasure contents, difficulty and refill times are per-actor properties (category Treasure). Content item IDs may be item assets, code presets or `Items.json` IDs.

---

## Saving

| Section | Kind | Version | Contents |
|---|---|---|---|
| `DATreasures` | World section, registered by `UDATreasureSubsystem` | 1 (`FDATreasureLedger::SectionVersion`) | Site ID to "empty until" (UTC unix seconds, or 0 = for good) |

- Times are real UTC time, so a chest that takes hours to refill neither refills early nor pays out twice across a restart; the clock keeps counting while the server is down.
- Sites that have refilled are pruned on save, so the section does not grow for ever.
- When a site registers, or a save loads, the subsystem tells it whether it is empty and for how much longer (`RestoreEmptied`).
- A damaged section or an unknown version is refused and changes nothing.
- Items waiting in an `Open` site are not saved; after a restart an open site is either empty (if it was emptied) or closed again.
- Barrows are not saved: a placed one is in the level; a spawned one is gone after a restart.

---

## Console and admin commands

| Command | Where | What it does |
|---|---|---|
| `DA.Dungeon.Show [seed]` | Console, server, non-shipping builds | Builds a generated barrow (default rules) 500 m above the first player and puts them in its entrance room. Without a seed it uses a random one. Run again to replace it in the same place. Logs "Barrow <seed>: <n> rooms and ways." |

Things to look at with it: walls facing in, no gaps beside corridor vaults, stairs walkable both ways, bones and coffins resting in the niches, torch brightness.

---

## Tests

Filter `DA.` (with the dot).

| Test | Covers |
|---|---|
| `DA.Encounters.Dungeon.Layout.BadLayoutsAreRefused` | `Validate` results |
| `DA.Encounters.Dungeon.Kit.OneRoomIsClosed` | A single room is closed on every side |
| `DA.Encounters.Dungeon.Kit.RoomsShareOneWall` | Neighbouring rooms don't double walls |
| `DA.Encounters.Dungeon.Kit.CorridorsAreVaulted` | Vaults and ledges |
| `DA.Encounters.Dungeon.Kit.StairsJoinStoreys` | Stairs between storeys |
| `DA.Encounters.Dungeon.Kit.DressingCanBeSwitchedOff` | Dressing switches |
| `DA.Encounters.Dungeon.Kit.EveryPieceHasMeshAndPlaceholder` | Settings and placeholders cover every piece |
| `DA.Encounters.Dungeon.Planner.EverySeedWorks` | Generated layouts always validate |
| `DA.Gameplay.World.Treasure.Contents` | Content rolls; weapons and armour refused |
| `DA.Gameplay.World.Treasure.DefaultsAreRealItems` | Chest and bell defaults name real items |
| `DA.Gameplay.World.Treasure.EmptiedSitesAreSaved` | The `DATreasures` ledger |

---

## Known gaps and open work

- Barrows are held by skeletal warriors, crypt ghouls and the Barrow-Wight, a party enters through a barrow gate, and a boss kill locks that party out for a while; bandit hideouts and Rootrot warrens follow the same pattern. Chests inside generated barrows still come from the treasure markers only.
- Generated barrows have no way out until a gate is placed (unless `bOpenEntrance`).
- No barrow is placed in `Lvl_SunderedReach`.
- Chests and bells are dressed by placeholder art where the packs are present; opened chests and dug bells show their spent look only once `dress_spent.py make` has been run ([Placeholder and Living Art](Placeholder-and-Living-Art)).
- No chest is set to need picks (`RequiredItemId` None by default).
- Exploration also has `Bell` and `Barrow` places; they are separate from these actors (see [Exploration and Discoveries](Exploration-and-Discoveries)).

---

## Related pages

- [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)
- [Exploration and Discoveries](Exploration-and-Discoveries)
- [World Map and Terrain](World-Map-and-Terrain)
- [Skills and Progression](Skills-and-Progression)
- [Dice and Checks](Dice-and-Checks): d20 rolls and skill modifiers
- [Editor Scripts and Tools](Editor-Scripts-and-Tools)
- [Items, Recipes and Inventory](Items-Recipes-and-Inventory)
- [Server Persistence](Server-Persistence)

Source files and docs:
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Dungeon/DADungeonTypes.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Dungeon/DADungeonKit.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Dungeon/DADungeonPlanner.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Dungeon/DADungeon.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAEncounters/Public/Dungeon/DADungeonSettings.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/World/DATreasureSite.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/World/DATreasureTypes.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Loot/DABarrowChest.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/World/DABuriedBell.h
- https://github.com/Raio-Core/DA/blob/master/Docs/TDD/16-Barrow-Dungeons.md
