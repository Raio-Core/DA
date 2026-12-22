# Building

Status: stage 1 of the free building design, unbuilt. Players cannot build yet and nothing in the game asks for a
structure yet; this is the record the later stages and growing towns use.

## What it is

`DABuilding` keeps one record per structure, whoever owns it. It depends on `DAGameplay` only, so towns
(`DALivelihoods`), housing and sieges can all use it.

| Part | Where | Notes |
| :--- | :--- | :--- |
| Rules | `FDAStructureLedger` | Plain data, no world. Every change goes through it. |
| Pieces | `FDAStructureParts` | Walls, floors, roofs and so on: placement, support, cost. Stored, not drawn yet. |
| Saving | `DAStructurePersistence` | World section `DAStructures`, version 1. |
| Shape | `FDAStructureShape` | The plain house, as boxes, from the replicated looks. |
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

A cell is 4 m wide and a storey 3 m high. Pieces stand on the ground, on walls or pillars below, or on a floor. Floors and
roofs also reach sideways: two cells for timber, one for stone and thatch. Anything that reaches further has nothing
holding it up. A wall between two cells is one place, whichever cell it was put from.

## Limits

Starting guesses until a town and a castle have been measured: 200 pieces per structure, 500 for a homestead, 3,000 for a
castle, 150,000 pieces and 20,000 structures per server, plots up to 150 m across.

## Not done yet

- Drawing and sending pieces, and the medieval house kit. Houses are flat-coloured boxes until then.
- The existing houses on the map are not structures, so plots do not avoid them.
- Player building, generated NPC plans, castles, sieges.

## Checking it

`Automation RunTests DA.Building`. In a running game on the server, `DA.Building.ShowStates` puts up one house in every
state in front of the first player: stakes, four steps of building, finished, boarded up, ruined. They are saved like any
other structure.
