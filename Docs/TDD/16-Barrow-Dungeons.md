# Barrow Dungeons

Status: the kit, a placeable dungeon and a small generator are built; the gate is unbuilt. No enemies, chests or boss yet.

## What it is

| Part | Where | Notes |
| :--- | :--- | :--- |
| Layout | `FDADungeonLayout` | Rooms, doors and markers on a grid. A cell is 4 m, a storey 4 m. |
| Kit | `FDADungeonKit` | Checks a layout and turns it into mesh placements. Pure data. |
| Generator | `FDADungeonPlanner` | Same seed and rules, same barrow. |
| In the world | `ADADungeon` | Placed in a level or spawned by the server. Only the layout and dressing are sent. |
| Way in and out | `ADADungeonGate`, `ADADungeonExit` | Takes a party into a dungeon of its own and back. |
| Open dungeons | `UDADungeonInstanceSubsystem` | Server only: who has which dungeon, and when it closes. |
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

## For later pieces

`GetMarkerLocations` gives floor positions for `Entrance`, `Enemies`, `Treasure` and `Boss`. The kit puts nothing there, so
spawn regions, chests and the boss can each use them. `bOpenEntrance` leaves a doorway in the first room for a barrow mouth.

A level with a dungeon needs a nav mesh volume around it for enemies.

## Checking it

`DA.Dungeon.Gate` on the server puts a gate in front of the first player that lets one person in; `DA.Dungeon.Gate 3 7` asks for a
party of three and uses seed 7. Look at: the prompt on the gate and the way out, everyone arriving on the floor, returning to the
same spot, and on a client over a network, how long the floor takes to appear.

`Automation RunTests DA.Encounters.Dungeon`. In a running game on the server, `DA.Dungeon.Show` builds a barrow 500 m above the first
player and puts them in it; `DA.Dungeon.Show 7` uses seed 7. Look at: walls facing in, no gaps beside corridor vaults, stairs
walkable both ways, bones and coffins resting in the niches, torch brightness.
