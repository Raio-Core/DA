# Building

Status: stages 1 to 4 of the free building design: the record, the drawing, and players building by hand on a
homestead of their own, and NPCs building in their towns. Stage 3 builds and passes its tests, but nobody has played it yet.
Stage 4 has not been built.

## What it is

`DABuilding` keeps one record per structure, whoever owns it. It depends on `DAGameplay` only, so towns
(`DALivelihoods`), housing and sieges can all use it.

| Part | Where | Notes |
| :--- | :--- | :--- |
| Rules | `FDAStructureLedger` | Plain data, no world. Every change goes through it. |
| Pieces | `FDAStructureParts` | Walls, floors, roofs and so on: placement, support, cost. |
| Sending | `FDAPartList` | The piece list packed to four bytes a piece, in chunks of 512. |
| Piece shape | `FDAPartShape` | Where a piece stands, its boxes, how a kit mesh is laid into it, when it shows. |
| Saving | `DAStructurePersistence` | World section `DAStructures`, version 2 (adds upkeep). Version 1 still loads. |
| Shape | `FDAStructureShape` | The plain house, as boxes, from the replicated looks. For structures with no pieces. |
| In the world | `UDAStructureSubsystem`, `ADAStructureActor` | Server only subsystem; one sleeping replicated actor per structure. |
| What is drawn | `FDAPieceCopies` | Which instanced copies belong to which piece, so one piece can change alone. |
| Plans | `FDABuildPlans`, `FDABuildTemplate` | Templates turned into pieces, and which materials the next pieces need. |
| Players | `UDAPlayerBuildSubsystem`, `UDAPlayerBuildComponent` | Server rules, and each player's channel for requests. |
| Land | `FDABuildLand` | Ground, slope, water, zones, what is near. The preview uses the same checks. |
| Build mode | `UDAUIBuildMode` (DAUI), `FDABuildAim`, `ADABuildPreview` | Keys, aiming, the outline and the panel. Client only. |
| Numbers | `UDAStructureSettings` | Project Settings > Game > DarkAge Building. |

## States

| From | To | How |
| :--- | :--- | :--- |
| Staked | Building, Standing | `SetProgress` (no bill) or `DeliverMaterials` (with a bill) |
| Staked | cleared | `ClearStructure`, cancels the plot |
| Staked | Standing | The first piece of `AddPart`, on an empty plot with no bill |
| Standing | Staked | The last piece is taken down with `RemovePart` |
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

## Players building

G turns build mode on and off. Without a plot nearby it stakes one: aim, R turns it, left click stakes. On their own plot
players choose a piece with the mouse wheel and its material with T, turn it with R, place it with left click, take down
the piece they look at with X, and pay upkeep with P. X twice gives up an empty plot or a ruin. G is a player hotkey; the
rest are in Project Settings > DarkAge UI > Building. While build mode is on these keys do not reach the character.

The client only proposes. Every request goes to `UDAPlayerBuildSubsystem`, which checks the builder (alive, loaded, saved,
owner), the reach, the land, the piece rules, the materials and the coin, and answers with an `EDABuildResult`. A plot's
height is worked out by the server.

- Materials come from the builder's bags as each piece goes up. Taking a piece down returns half, rounded down, and is
  refused when the bags have no room or other pieces rest on it.
- Pieces can be added to an empty staked plot, or to a standing structure made of pieces. Never to one with a bill, whose
  pieces are paid for together, nor to a plain house.
- Only the pieces that changed are redrawn, and only the changed entries of the list are sent.

Everything is in Project Settings > DarkAge Building > Player building: the kinds of plot (size, number per player, price,
upkeep, allowed zones, guild land), the pieces on offer, materials on or off, refund, reach, what plots must keep away from,
slope and water. Place a `DA Keep Clear Marker` in a level to keep any other area free of structures.

By default a homestead is 32 x 32 m, one per player, in any zone but not on land guilds can claim, 300 m from a player
start, 150 m from a settlement, 30 m from a shrine and 3 m from anything that can be gathered. "Allowed Zones" can limit it
to borderland and wilds once the maps have risk zones.

### Guild Keeps

"Keep for your guild" is a second kind of plot: 48 x 48 m, up to 1,500 pieces, owned by the guild and built by its members.
It must stand wholly inside a region that guilds can claim, and it is what a siege there breaks. `UDAKeepSubsystem` holds
its rules; the numbers are in Project Settings > DarkAge Guilds. See [Guild Territory and Sieges](10-Guild-Territory-and-Sieges.md).
Any plot kind can be made a Keep with "Guild Keep". Keeps pay no plot upkeep.

### Upkeep

These are PR 99's housing rules, moved here: 25 pence a week, trouble after two missed weeks. Weeks are real ones. What is
owed is taken from the owner's purse while they are online. After 2 missed weeks a building is boarded up (paying restores
it) and an empty plot is taken back; after 4 it is a ruin; after 6 the ruin is cleared. Time during which the server was off
is given back. Every number, and upkeep itself, can be changed or switched off.

## NPC building

Stage 4, not built or played yet. The town decides that it needs a house (`UDATownGrowthSubsystem`, see `15-Living-Towns.md`);
`FDANpcBuilders` decides whose it is, what it looks like and what it is made of; `FDABuildPlans` lays the pieces.

- **Whose.** The richest resident with no plot in the household claims it. Houses of the dead pass to the widow or widower,
  then the eldest child, then the town. Moving in changes the owner only: NPCs still sleep where they were founded.
- **What.** A template is picked by weight from those that suit the owner's trade and coin, the town's size, its faction and the
  settlement, then drawn up from a seed: width, windows, doors and side differ from house to house. The plan is saved, so
  later changes to templates never alter a building already begun. Defaults: hut, cottage, farmstead, workshop, town house.
- **Of what.** Woodland towns use timber and thatch, stony ones stone and slate, unless the faction has a taste of its own.
- **With what.** Each town has a store of logs, planks and stone. A plot is staked once the store holds half the bill. Each day
  the crew brings what the next pieces cost, in the order they go up; with no stone for the foundations no wall is raised.
  Builders fill the store by felling and quarrying, as much as the surveyed land gives, and saw planks as they are needed.

| Switch | Where |
| :--- | :--- |
| All town building, on or off | DarkAge Towns > Growth > Towns Build |
| One settlement: on or off, number at once, allowed templates | `DA Settlement` > Building |
| Regions that never build (the starting town) | DarkAge Towns > NPC building > Towns That Never Build |
| Number at once per town and in the world, pieces per building | NPC building > Building |
| Templates, or a building laid out by hand piece by piece | NPC building > Templates |
| A faction: builds or not, walls, roof, liking for each template | NPC building > Factions |
| Claiming, materials, gathering, yields, store size | NPC building > Owners, Materials |

A house is two cells deep under one ridge, because a roof piece climbs a whole storey. Town plots (11 x 10 m) hold three cells
each way; wider templates need a larger Plot Half Extent.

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

- Structures without pieces are still flat-coloured boxes: town houses begun before stage 4, or with templates off.
- Wall corners: walls end at the corner of the cell, so thick stone walls leave a small notch outside. Gable ends are open.
- The existing houses on the map are not structures, so plots do not avoid them.
- Player building: friends or guild mates building on your plot, delivering materials to a frame, hirelings hauling, town
  plots, furniture (PR 99's cap of 30), undo.
- Plots avoid ground below sea level, but not rivers and lakes above it (`Data/World/sundered_reach_water.json`). Put a
  `DA Keep Clear Marker` over those until the server reads that file.
- Doors are openings: they do not open, close or lock.
- NPC castles, sieges. NPCs moving into the house they own, adding rooms, and walking to the site to work on it.
- Generated NPC plans and castles.

## Checking it

`Automation RunTests DA.Building`. To measure a castle:

1. Stand on open, flat ground on a throwaway save, with a second player as a client.
2. Server console: `DA.Building.TestCastle` (3,000 pieces, or `DA.Building.TestCastle 1500`; a second number such as `0.5`
   leaves it half built). It logs how long checking and building took.
3. Both consoles: `DA.Building.Measure` logs pieces received and shown, pieces without a kit mesh, boxes, mesh copies and
   build time. Then `stat unit` with the castle in view and with your back to it, and `stat net` as the client walks up.
4. Server: `DA.Building.ClearDebug` removes the test castle and the houses below, and nothing else.

NPC building, on a throwaway save: `da growtown <region> 10 thriving` runs ten days in a town, `da town <region>` shows its
store and buildings, and `da stocktown <region> Item_Stone 100` puts goods in the store. Look at the houses from all sides: do
doors open onto clear ground, can the stairs be climbed, and does each town have its faction's look?

Building by hand, on a throwaway save, as listen server and one client:

1. In PIE players have no lasting ID. Switch off "Only Saved Players" (Player building), or saving in PIE.
2. `DA.Building.IgnoreLand 1` in both consoles lets you stake on a test map near the player start.
3. Get a few coins and some logs, planks and stone, or switch off "Use Materials".
4. Press G, stake, and build a foundation, walls, a floor and a roof. The outline is green where the server agrees.
5. Watch from the other player: pieces appear one by one, and the rest does not flicker.
6. Take down a wall that holds a floor (refused), then the roof (works, half the materials back).
7. Restart the server: the house, its owner and the paid time are still there.
8. Set "Days Per Week" to 0.001 (a week is 86 seconds) and "Check Seconds" to 10, empty the purse, and watch it get boarded
   up, fall in and go.
9. Attack, block and heal must not fire in build mode, and must work again after leaving it.

In a running game on the server, `DA.Building.ShowStates` puts up one house in every
state in front of the first player: stakes, four steps of building, finished, boarded up, ruined. They are saved like any
other structure.
