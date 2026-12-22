# Building

Status: stages 1 and 2 of the free building design (stage 2 unbuilt). Players cannot build yet and nothing in the game
asks for a structure yet; this is the record and the drawing that the later stages and growing towns use.

## What it is

`DABuilding` keeps one record per structure, whoever owns it. It depends on `DAGameplay` only, so towns
(`DALivelihoods`), housing and sieges can all use it.

| Part | Where | Notes |
| :--- | :--- | :--- |
| Rules | `FDAStructureLedger` | Plain data, no world. Every change goes through it. |
| Pieces | `FDAStructureParts` | Walls, floors, roofs and so on: placement, support, cost. |
| Sending | `FDAPartList` | The piece list packed to four bytes a piece, in chunks of 512. |
| Piece shape | `FDAPartShape` | Where a piece stands, its boxes, how a kit mesh is laid into it, when it shows. |
| Saving | `DAStructurePersistence` | World section `DAStructures`, version 1. |
| Shape | `FDAStructureShape` | The plain house, as boxes, from the replicated looks. For structures with no pieces. |
| In the world | `UDAStructureSubsystem`, `ADAStructureActor` | Server only subsystem; one sleeping replicated actor per structure. |
| Numbers | `UDAStructureSettings` | Project Settings > Game > DarkAge Building. |

## States

| From | To | How |
| :--- | :--- | :--- |
| Staked | Building, Standing | `SetProgress` (no bill) or `DeliverMaterials` (with a bill) |
| Staked | cleared | `ClearStructure`, cancels the plot |
| Building | Standing | Progress reaches 1 |
| Building, Standing | Derelict | `SetState`. Progress is kept |
| Derelict | Building | `SetState`, if it was never finished |
| Derelict | Standing | `SetState`, if it was finished |
| Derelict | Ruined | `SetState` |
| Building, Standing, Derelict | Ruined | `ChangeIntegrity` reaches 0 |
| Ruined | cleared | `ClearStructure` |

Clearing frees the caller's key and the ground. Ids are never reused.

## For callers

- Use a stable `CallerKey` per plot. Asking again with a known key returns `AlreadyExists` and the same id.
- `NotReady` means the world save is not loaded, or was refused. It never means "no buildings": try again later.
- `DeliverMaterials` returns what was accepted. Take only that from the giver.
- Register roads and fields with `RegisterKeepClear` at begin play. They are not saved.
- Call `SetWorldClock` with the simulation's saved clock at begin play. Without it, times start from 0 after a restart.
- `bProtected` needs `bStartStanding`, and nobody can change such a structure afterwards.
- Changes made while loading a save are not announced through `OnStructureChanged`.

## Pieces and support

A cell is 3 m wide and a storey 3 m high, the size of the medieval house kit (stage 1 had 4 m by mistake). Pieces stand on the ground, on walls or pillars below, or on a floor. Floors and
roofs also reach sideways: two cells for timber, one for stone and thatch. Anything that reaches further has nothing
holding it up. A wall between two cells is one place, whichever cell it was put from.

## Drawing and sending pieces

- The server sends each structure's looks and piece list once, when a player comes near. While it is being built only the
  looks change, and each machine works out which pieces are up. 3,000 pieces are about 12 KB, plus the engine's overhead.
- Collision is always the plain boxes, on the server and on every client, whether or not the machine has the kit. So the
  kit's own collision is never used, and players with and without it walk on the same thing.
- Looks are one instanced mesh per kit mesh and structure. Which mesh stands for which piece is Project Settings > DarkAge
  Building > Kit. A mesh is stretched to fill its piece, so its pivot does not matter, but its front (or the low side of a
  slope) must be its +Y.
- The kit is bought and not in git. Pieces whose mesh is missing are drawn as flat-coloured boxes. Nothing on a map refers to
  these meshes, so a packaged game needs `/Game/Medieval_Environment/Medieval_Houses_Vol2/Meshes` added to "Additional
  Asset Directories to Cook", or it will show boxes.
- The kit has no battlements or stone pillars: battlements are squeezed wall meshes, stone pillars are buttresses.
- Abandoned buildings lose about a quarter of their roof pieces. Ruins keep foundations and about half of the ground floor.

## Limits

Starting guesses until a town and a castle have been measured: 200 pieces per structure, 500 for a homestead, 3,000 for a
castle, 150,000 pieces and 20,000 structures per server, plots up to 150 m across. Whatever the
settings say, no structure may have more than 8,000 pieces, because a list is sent whole and the engine drops a player who
is sent more than 64 KB at once.

## Not done yet

- Structures without pieces are still flat-coloured boxes. Towns get kit houses when something gives them piece lists.
- Wall corners: walls end at the corner of the cell, so thick stone walls leave a small notch outside. Gable ends are open.
- Every change to a structure with pieces rebuilds all of it. Fine for slow building; damage to single pieces needs better.
- The existing houses on the map are not structures, so plots do not avoid them.
- Player building, generated NPC plans, castles, sieges.

## Checking it

`Automation RunTests DA.Building`. To measure a castle:

1. Stand on open, flat ground on a throwaway save, with a second player as a client.
2. Server console: `DA.Building.TestCastle` (3,000 pieces, or `DA.Building.TestCastle 1500`; a second number such as `0.5`
   leaves it half built). It logs how long checking and building took.
3. Both consoles: `DA.Building.Measure` logs pieces received and shown, pieces without a kit mesh, boxes, mesh copies and
   build time. Then `stat unit` with the castle in view and with your back to it, and `stat net` as the client walks up.
4. Server: `DA.Building.ClearDebug` removes the test castle and the houses below, and nothing else.

In a running game on the server, `DA.Building.ShowStates` puts up one house in every
state in front of the first player: stakes, four steps of building, finished, boarded up, ruined. They are saved like any
other structure.
