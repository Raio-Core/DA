# Barrow Dungeons

Status: the kit, a placeable dungeon and a small generator are built; the gate, the enemies and the boss are unbuilt. No chests yet.

## What it is

| Part | Where | Notes |
| :--- | :--- | :--- |
| Layout | `FDADungeonLayout` | Rooms, doors and markers on a grid. A cell is 4 m, a storey 4 m. |
| Kit | `FDADungeonKit` | Checks a layout and turns it into mesh placements. Pure data. |
| Generator | `FDADungeonPlanner` | Same seed and rules, same barrow. |
| In the world | `ADADungeon` | Placed in a level or spawned by the server. Only the layout and dressing are sent. |
| Way in and out | `ADADungeonGate`, `ADADungeonExit` | Takes a party into a dungeon of its own and back. |
| Open dungeons | `UDADungeonInstanceSubsystem` | Server only: who has which dungeon, and when it closes. |
| Who lives there | `UDADungeonGarrison` | A component on every dungeon: packs, boss, drops. Server only. |
| Who stands where | `FDADungeonGarrisonPlanner` | Same layout, rules and seed, same enemies. Pure data. |
| Ways through doorways | `FDADungeonMap` | So enemies can notice and chase without a nav mesh. Pure data. |
| Meshes, torch light, distances | `UDADungeonSettings` | Project Settings > Game > DarkAge Dungeons. |

## The pack

Modular Dungeon Collection, at its own scale and with its own materials. It is purchased, so it is not in git: copy its
`Content/Dungeon_Modular_V1` folder to `Content/Dungeon_Modular_V1` on each machine, with the editor closed.

Without it, every piece is grey boxes of the same size and the dungeon can still be walked. Server and clients must either all
have the pack or all lack it, because both build the collision.

The meshes are only named in settings, so a packaged build leaves them out until `/Game/Dungeon_Modular_V1/Meshes` is added
under Project Settings > Packaging > Additional Asset Directories to Cook.

Sizes and pivots were read from the pack's files, and the way pieces face from its example map. They are written at the top of
`DADungeonKit.h`. To use another pack, its pieces must match them.

## Placing one by hand

Drop a `DADungeon` in the level. Each one has its own `Auto Layout` switch in the details panel:

| Auto Layout | What it does |
| :--- | :--- |
| On (default) | Lays itself out from `Seed` and `Rules`. `Try Another Seed` rolls a new one. |
| Off | Built by hand from the rooms, doors and markers in `Layout`. One room is enough. |

Switching it off keeps the last automatic layout, so you can start from a generated barrow and edit it. Switching it back on
overwrites the hand-made layout.

Also per dungeon, for both kinds of layout:

- `Rules` (automatic only): number of rooms, side rooms and stairs, room sizes, corridor length, share of crypts, open entrance.
- `Dressing`: torches and their brightness, braziers, vaults, pillars, burial niches, coffins, and the chance of bones and rubble.
- `Mesh Overrides`: other meshes for this dungeon only. They must fit the sizes in `DADungeonKit.h`.

For a reusable kind of dungeon, make a Blueprint of `DADungeon` and set its defaults. Blueprints can also call `Regenerate` and
`Set Layout` on the server.

| Room | Notes |
| :--- | :--- |
| Chamber | Plain walls. Pillars from 4 by 4 cells. |
| Crypt | Burial niches in every wall with solid rock behind it. |
| Corridor | One cell wide, vaulted, along `Turn`. |
| Stairs | Two cells long, one storey down along `Turn`. `Cell` is the top end. Doors only at the two ends. |

Rooms never sit above each other, even on different storeys. A door with no room behind it leads out of the dungeon. A layout
that breaks a rule is not built, and the log says which rule.

## The gate

Place a `DADungeonGate` at a barrow, with its +X pointing out towards the players. Interact (E) sends one request; the server
does the rest from its own party list and positions:

1. Counts the party members who are online, standing and within `Gather Range` of the gate.
2. Refuses, with a line of chat saying why, unless they are `Min Party Size` to `Max Party Size` (3 to 5).
3. Builds the party's own dungeon and moves them all in together.

Each player leaves on their own through the way out, back to the spot where they stood when they went in. Members who died, came
late or stepped out may follow while the dungeon is open. It closes once nobody has been inside for `Close When Empty Seconds`,
and what was left inside goes with it.

| Setting on the gate | Notes |
| :--- | :--- |
| `Party Rules` | Smallest and largest party, gather range, only the leader opens, members may follow. A smallest party of 1 lets a lone player in. |
| `Dungeon Class` | A Blueprint of `DADungeon`: automatic or built by hand. Each party gets a copy. |
| `Placed Dungeon` | Uses a dungeon standing in the level as it is, for hand-placed contents. One party at a time. |
| `Seed Override` | 0 = a new barrow each time. Does nothing to hand-built or placed dungeons. |
| `Entrance Tag`, `Exit Tag` | Component tags in the dungeon Blueprint, or tags on actors inside a placed dungeon, for where the party arrives and where ways out stand. |
| `Gate Mesh`, `Exit Mesh` | Each with a transform. Empty = a plain slab. |

Without tags, players arrive at the `Entrance` marker (or the first room), and a way out fills every door that leads out of the
dungeon (or stands against a wall of the arrival room).

Copies are built 1 km straight above their gate and 700 m apart (Project Settings > DarkAge Dungeons), beyond the 600 m at which
clients are sent a dungeon.

Known gaps:

- Zone risk is looked up where the player stands. A zone volume that does not reach 1 km up leaves the dungeon in the default zone.
- Parties are not saved and there is no lockout: a new party gets a new dungeon at once. Settle this before chests go in.
- Gates have to be placed by hand; no map has one yet.

## Who lives there

The undead, by default: skeletal warriors (`Enemy_Barrow_Warrior`) hold the chambers, crypt ghouls (`Enemy_Barrow_Ghoul`) nest
in the crypts, some crypts have both, and the Barrow-Wight (`Boss_BarrowWight`) waits in the last chamber with two warriors. At
half health the wight calls two or three ghouls. An average generated barrow holds about 19 enemies.

Select `Garrison` in the component list of a `DADungeon`, or of a Blueprint of one for a gate's `Dungeon Class`. Every dungeon
has its own settings:

| Setting | Notes |
| :--- | :--- |
| `Enemies` | Off = nobody lives here. |
| `Packs` | Each room with an `Enemies` marker gets one pack that fits: chambers or crypts, smallest room, how deep down, weight, and how many of which enemy. |
| `Empty Room Chance`, `Treasure Guard Chance` | How often an `Enemies` room is left empty (0%) and a `Treasure` room guarded (50%). |
| `Count Scale` | More or fewer in every pack, retinue and wave. Never changes the boss. |
| `Boss` > `Boss`, `Retinue`, `Waves` | Who it is, who stands with it, and who joins at what health. Any enemy or boss can be picked. |
| `Boss` > `Killed First` | Share of the other enemies that must die before the boss appears. 0 = none. |
| `Boss` > `Rises When Entered` | The boss appears only once a living player is in its room, with `Rising Message` in chat. |
| `Loot` | Adds to or replaces what an enemy drops, here only. No enemy named = all but the boss. |
| `Region` | Where the deaths count for quests and rumours. |
| `Refill Seconds` | For dungeons that stand open in the level. 0 = never. A gate fills its dungeon for every party anyway. |

Health, attacks, phases and usual drops belong to the enemy itself: make a `DAEnemy` asset with the same ID to replace a preset.
Blueprints can call `Populate`, `Clear` and `Raise Boss` on the server, and listen to `On Boss Appeared`, `On Boss Defeated` and
`On Cleared` for doors, chests or music.

Drops are bone, now and then a catalyst (`Item_BarrowAlloy`, `Item_GhoulTalon`), and the wight's crown (`Item_WightCrown`), its
trophy. No coin. Finished gear is not offered in the lists, and is taken out with a warning if an enemy's own table has it.

Dungeons built while the game runs have no nav mesh. Enemies in a dungeon measure how far a player is on foot, walk from doorway
to doorway, go around coffins and pillars, and never strike through a wall. They leave anyone outside alone. With a nav mesh
they use that.

Known gaps:

- With no lockout, the wight and its catalysts can be fought for again as soon as a party has left and come back.
- Nothing uses the two catalysts yet: the catalyst crafting code has its own IDs (`cat_barrow_alloy` and so on).
- Enemies that chase in a group can bunch up in a doorway.
- Numbers are tuned on paper only, for a party of 3 to 5.

## For later pieces

`GetMarkerLocations` gives floor positions for `Entrance`, `Enemies`, `Treasure` and `Boss`. The garrison
fills `Enemies` and `Boss` rooms; chests can use `Treasure`. `bOpenEntrance` leaves a doorway in the first room for a barrow mouth.

## Checking it

`DA.Dungeon.Gate` on the server puts a gate in front of the first player that lets one person in; `DA.Dungeon.Gate 3 7` asks for a
party of three and uses seed 7. Look at: the prompt on the gate and the way out, everyone arriving on the floor, returning to the
same spot, and on a client over a network, how long the floor takes to appear.

For the enemies, look at: warriors in chambers and ghouls in crypts, nobody in the first room, chasing through doorways and down
stairs without sticking, nobody noticing or hitting you through a wall, the wight changing phase at 65% and 30% health, and the
ghouls joining at 50%.

`Automation RunTests DA.Encounters.Dungeon`. In a running game on the server, `DA.Dungeon.Show` builds a barrow 500 m above the first
player and puts them in it; `DA.Dungeon.Show 7` uses seed 7. Look at: walls facing in, no gaps beside corridor vaults, stairs
walkable both ways, bones and coffins resting in the niches, torch brightness.
