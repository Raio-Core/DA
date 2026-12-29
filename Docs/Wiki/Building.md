# Building

The `DABuilding` module keeps one server-side record for every structure in the world, whoever owns it: an NPC household, a town, a guild or a player. It holds the rules for how a structure moves from staked plot to finished building to boarded-up shell to ruin, how materials are delivered, how damage and repair work, where plots may go, and how a building made of individual pieces (walls, floors, roofs) is checked, stored, sent to clients and drawn. Towns that grow and shrink already use it; player building, generated NPC plans, castles and sieges are later stages that will sit on top of it.

The module depends on `DAGameplay` only, so `DALivelihoods` (towns), housing and sieges can all use it.

Module source: [Source/DABuilding](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding). Design notes: [Docs/TDD/15-Building.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/15-Building.md).

Status (from the TDD): stages 1 and 2 of the free building design. Players cannot build yet. What exists is the record, the rules and the drawing that later stages and growing towns use.

---

## How it plays

There is no player building on master. What a player can see:

1. **Town houses appear over days.** After each daily town count, a thriving town with builders stakes out a free plot near its heart. Four corner stakes with lines between them mark it; people can walk through a staked plot.
2. **Houses rise in stages.** A plain house (no pieces) grows from a stone footing, then a timber frame, then walls, then a thatched roof laid in strips, following the structure's progress.
3. **Houses are let go.** A shrinking town boards up its own houses from the edge in. A boarded-up (derelict) house gets planks across the door and holes in the roof.
4. **Houses fall.** After enough days derelict, a house becomes a ruin: wall stumps and rubble.
5. **Piece-built structures** (for now only the debug test castle) show their pieces going up in build order as progress rises, lose about a quarter of their roof pieces when abandoned or badly damaged, and keep their foundations and about half of the ground floor as a ruin.

Houses placed by hand in the level are not structures and never change.

---

## Rules and numbers

### Structure states (`EDAStructureState`)

| State | Meaning |
| --- | --- |
| `Staked` | Plot marked out, nothing built. Progress is exactly 0. No collision. |
| `Building` | Work under way, 0 < progress < 1. |
| `Standing` | Finished, progress 1. |
| `Derelict` | Boarded up and empty. Progress is kept (above 0, up to 1). |
| `Ruined` | Fallen in. |

Allowed moves (`FDAStructureLedger::IsMoveAllowed`, plus progress and integrity rules):

| From | To | How |
| --- | --- | --- |
| Staked | Building or Standing | `SetProgress` (no bill) or `DeliverMaterials` (with a bill) |
| Staked | cleared | `ClearStructure`, cancels the plot |
| Building | Standing | Progress reaches 1. A caller cannot set `Standing` by `SetState` from `Building`: finishing is progress's job. |
| Building, Standing | Derelict | `SetState`. Progress is kept. |
| Derelict | Building | `SetState`, if it was never finished (progress below 1) |
| Derelict | Standing | `SetState`, if it was finished |
| Derelict | Ruined | `SetState` |
| Building, Standing, Derelict | Ruined | `ChangeIntegrity` brings integrity to 0 |
| Ruined | cleared | `ClearStructure` |

```mermaid
stateDiagram-v2
    [*] --> Staked: RequestStructure
    [*] --> Standing: RequestStructure (bStartStanding)
    Staked --> Building: progress > 0
    Staked --> Standing: progress = 1
    Building --> Standing: progress = 1
    Building --> Derelict: SetState
    Standing --> Derelict: SetState
    Derelict --> Building: SetState (unfinished)
    Derelict --> Standing: SetState (finished)
    Derelict --> Ruined: SetState
    Building --> Ruined: integrity 0
    Standing --> Ruined: integrity 0
    Derelict --> Ruined: integrity 0
    Staked --> [*]: ClearStructure
    Ruined --> [*]: ClearStructure
```

Asking for the state a structure is already in returns `Ok` and changes nothing. Clearing frees the caller's key and the ground. Structure IDs (`FDAStructureId`, 64-bit, 0 = none) are never reused.

### Progress and material deliveries

- **No bill** (`FDAStructureRequest::Bill` empty): the caller paces the work with `SetProgress`. Progress never goes down, is clamped to at most 1, and is allowed only while `Staked` or `Building`. Above 0 makes it `Building`; 1 makes it `Standing`. No materials are counted as spent. `SetProgress` on a structure with a bill is `BadRequest`.
- **With a bill**: progress comes only from `DeliverMaterials`. For each offered line, the ledger accepts at most what the bill still needs (`bill count - delivered count`) and returns exactly what it accepted in `OutAccepted`. **The caller must take only that from the giver.** Progress is `delivered / needed` across all lines, held at most `0.9999` until every last item is in, then exactly 1. Any offered count of 0 or less makes the whole call `BadRequest`. Deliveries are allowed only while `Staked` or `Building`.
- Who delivered what is not kept here (the comment on `Delivered` says it belongs in a public works ledger).

Bill limits (`FDAStructureLedger`): at most 16 lines (`MaxBillLines`), each item once, count 1..1000000 (`MaxBillCount`).

### Damage, repair and integrity

- `ChangeIntegrity(Id, Delta, Cause)`: negative is damage, positive is repair. Integrity is clamped to 0..100 (starts at 100).
- Not allowed on `Staked` or `Ruined` structures (`BadStateChange`). A ruin cannot be repaired.
- Reaching 0 makes the structure `Ruined`.
- `Cause` is only logged (verbose).
- What clients see is integrity in quarters (`IntegrityStep`, 0..4, rounded up). At 2 or below (half or worse), roofs show holes as if derelict.

### Protected structures

- `bProtected` on the request means nobody may change, damage or clear the structure afterwards: every change returns `Protected`. Meant for the hand-made starting town.
- `bProtected` needs `bStartStanding` (a request with `bProtected` but not `bStartStanding` is not sound), because something nobody may change could otherwise never be finished.
- `bStartStanding` skips straight to `Standing` with progress 1, for buildings that exist when the world is founded. It counts no materials as delivered.

### Plots and overlap rules

- A plot is a turned rectangle on the ground: middle, yaw and half extents (`FDAFootprint`). Only the location and yaw of the request's transform are used; pitch, roll and scale are dropped. The building's front faces local +X.
- Two plots **overlap** if they intersect by more than 1 cm (`Slack`); plots may share an edge. The test is a quick circle check, then a separating-axis test on the four edge directions of both rectangles.
- A plot must also be clear of every **keep-clear area** registered with `RegisterKeepClear` (roads, fields, a town's market square, the starting town). Keep-clear areas are **not saved**: callers register them at begin play. Registering the same key again moves or resizes it.
- Structures are indexed by the 64 m ground tiles (`TileSize = 6400` cm) their plot circle touches, so overlap checks only look nearby.
- `IsFootprintClear` returns the blocker's key (a keep-clear key or another structure's caller key).

### Request rules (`FDAStructureLedger::IsSound` and `RequestStructure`)

A request is refused as `BadRequest` unless:

- `CallerKey` and `Purpose` are set;
- `OwnerKind` is a known value and `OwnerKey` is set exactly when `OwnerKind` is not `None`, at most 128 characters (`MaxOwnerKeyLength`);
- the location is finite and within 100 km of the origin (`MaxCoordinate = 1.0e7` cm), yaw finite;
- plot half extents are finite, above 0, at most `MaxPlotHalfExtent` and at least `MinPlotHalfExtent`;
- `bProtected` implies `bStartStanding`;
- the bill is sound.

Other answers: a known `CallerKey` returns `AlreadyExists` with the existing ID (safe to repeat), too many structures returns `LimitReached`, an overlapping plot returns `NotClear`.

| `FDAStructureRequest` field | Default | Meaning |
| --- | --- | --- |
| `CallerKey` | None | Unique and saved, e.g. `Region_X_Plot07`. Freed when cleared. |
| `Purpose` | None | Open list: Home, Granary, Mill, Workshop, Wall, Keep, Homestead, Castle... Also picks the piece limit. |
| `Region` | None | NPC region (`FDANpcRecord::HomeRegion`), for `GetInRegion`. |
| `TerritoryId` | None | `ADATerritoryVolume` ID. |
| `OwnerKind` | `None` | `None`, `Household`, `Town`, `Guild`, `Player`. |
| `OwnerKey` | empty | Household: head's `FDANpcId` as text. Town: the region. Guild: `FDAGuildId` as text. Player: `FDAPlayerKey`. |
| `Transform` | identity | Ground position and yaw. |
| `PlotHalfExtent` | (800, 800) cm | Half depth (X) and half width (Y). The shape always fits inside. |
| `Style`, `Seed` | None, 0 | Look variation. |
| `Bill` | empty | Materials; empty = paced by `SetProgress`. |
| `bProtected`, `bStartStanding` | false | See above. |

### Limits (`FDAStructureLimits`, Project Settings > Game > DarkAge Building > Limits)

| Setting | Default | Meaning |
| --- | --- | --- |
| `MaxStructures` | `20000` | Structures on one zone server. |
| `MaxPartsOnServer` | `150000` | Pieces on one server, all structures together. |
| `MaxPartsPerStructure` | `200` | Pieces in one structure whose purpose is not listed below. |
| `MaxPartsByPurpose` | `Homestead` 500, `Castle` 3000 | Pieces by purpose. |
| `MaxPlotHalfExtent` | `7500` cm | Largest half width or depth (a 150 m castle). |
| `MinPlotHalfExtent` | `50` cm | Smallest. |

Whatever the settings say, no structure may have more than **8000** pieces (`FDAPartList::MaxPieces`), because a piece list is sent whole and the engine drops a player who is sent more than 64 KB at once. The TDD calls all these "starting guesses until a town and a castle have been measured".

### Pieces and support (`FDAStructureParts`, `FDAPartRules`)

A piece (`FDAStructurePart`, 9 bytes saved) has a kind, a material, a turn, a cell (X, Y counted from the middle of the plot as signed bytes), a storey Z (0 at the ground), health (0..100) and a build order.

| `EDAPartKind` | Stands | Carries the storey above? |
| --- | --- | --- |
| `Foundation` | fills a cell, storey 0 only | holds up walls, window, doorway, fence, battlement, pillar, stairs on its own cell edges and middle |
| `Floor` | fills a cell | same as foundation, and reaches sideways |
| `Wall`, `Window`, `Doorway` | on the cell edge `Turn` names | yes |
| `Fence`, `Battlement` | on the cell edge `Turn` names | no |
| `Pillar` | middle of the cell | yes |
| `Stairs` | middle of the cell, facing `Turn` | no |
| `Roof` | its own roof slot in the cell | no; reaches sideways |

`Turn` 0 = +X edge, 1 = +Y, 2 = -X, 3 = -Y. A wall between two cells is one place whichever cell it was put from (`GetSlot`): the -X edge of a cell is the +X edge of its neighbour. Two pieces in the same slot cannot both exist.

| `EDAPartMaterial` | Sideways reach (default) | Default cost item |
| --- | --- | --- |
| `Thatch` | `ThatchReach` 1 cell | `Item_Log` (no straw item exists yet; a thatched roof costs its rafters) |
| `Timber` | `TimberReach` 2 cells | `Item_Plank` |
| `Stone` | `StoneReach` 1 cell | `Item_Stone` |

**Support rule** (`FindUnsupported`): every piece on storey 0 except roofs stands on the ground. Above that, a piece is held up by a wall, window, doorway or pillar on the storey below (walls hold the edge above them and the floors and roofs of both cells beside them; pillars hold the middle, floor and roof slot above), or by a foundation or floor in its own cell. Floors and roofs also reach sideways to neighbouring cells, one cell per step, as far as their material allows. The check spreads outwards in rings so each piece is settled at its shortest reach. Losing a piece and asking again gives what falls with it.

**Validation** (`Validate`) refuses a list if any piece has an unknown kind, material, turn (above 3) or health (above 100); is on a storey below 0 or above `MaxStorey`, or is a foundation not on storey 0; lies outside the plot (a cell covers half a cell each side of its number, 1 cm slack); shares a slot; or has nothing holding it up.

| `FDAPartRules` setting | Default | Meaning |
| --- | --- | --- |
| `CellSize` | `300` cm | Width and depth of a cell. Matches the 3 m walls of the medieval house kit (stage 1 used 4 m by mistake). |
| `StoreyHeight` | `300` cm | Height of a storey. |
| `MaxStorey` | `12` | Highest storey a piece may stand on. |
| `ThatchReach`, `TimberReach`, `StoneReach` | 1, 2, 1 | Sideways reach in cells. |
| `Costs` | empty on master | Per kind and material item lists (`FDAPartCost`). The first entry that fits is used. |
| `DefaultCostCount` | `2` | Cost, in the material's default item, for a kind and material with no `Costs` entry. |

`MakeBill` totals a piece list into one line per item, sorted by item ID. With the defaults and no `Costs` entries, every piece costs 2 of its material's default item.

Pieces can be given only while a structure is `Staked` (`SetParts`), and the list must fit the purpose's limit, the 8000 cap and the server total.

### Piece shapes and collision (`FDAPartShape`)

Pure, so the server and every client agree on what can be walked on. Sizes are read from the medieval house kit's meshes and collision ([DAPartShape.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Private/DAPartShape.cpp)):

| Constant | Value (cm) |
| --- | --- |
| Stone wall thickness | 46 |
| Timber wall thickness | 20 |
| Floor top / floor thickness | 10 / 25 |
| Doorway gap width x height | 144 x 240 |
| Window gap width, bottom, top | 60, 140, 200 |
| Fence (rail) height | 115 |
| Stair width | 150, in 10 steps |
| Foundation depth below ground | 150 (so no corner hangs in the air on a slope) |
| Battlement height / parapet height | 190 / 100 |
| Roof thickness | 24 |
| Pillar | 70 x 70 stone, 24 x 24 timber |

Doorways and windows are wall panels around a gap. Battlements are a parapet with two merlons, leaving half a gap at each end so neighbours make whole gaps. Stairs climb from the edge `Turn` names. A roof is one sloped slab per cell whose low side is +X.

**Collision is always these plain boxes**, on the server and every client, whether or not the machine has the kit. The kit's own collision is never used, so players with and without the kit walk on the same thing.

### What clients see (`FDAStructureLooks`)

The small struct sent to every nearby player: ID, purpose, style, seed, state, progress in twentieths (`ProgressStep`, rounded down, so only a finished building shows as finished), integrity in quarters (`IntegrityStep`), plot half size in whole cm, and the number of pieces (0 = the plain house).

Which pieces are shown (`FDAPartShape::IsShown`):

- `Staked`, or a piece beyond `NumParts * ProgressStep / 20` in build order: hidden.
- `Ruined`: foundations, and about half (a seeded one-in-two pick) of the non-roof pieces on storey 0.
- `Derelict`, or `IntegrityStep` at 2 or below: about a quarter (one-in-four) of roof pieces are missing.

The picks use a fixed integer hash of the seed and piece index, so every machine agrees.

### The plain house (`FDAStructureShape`)

A structure with no pieces is drawn as a timber-framed, thatched house built from boxes. The same looks always give the same boxes on server and clients. Per house, a seeded roll picks size (a share between `SmallestShare` and 1 of the plot less the yard, capped at `LargestHouse`), wall height, roof pitch, a chimney (60 %) on one side, and stone walls (25 %). Work shows in stages: footing done at progress 0.2, frame at 0.45, walls at 0.75, then roof strips (5 per side). A derelict house gets three boards across the door and two missing roof strips; a ruin is wall stumps (10 % to 60 % of wall height) and scattered rubble.

| `FDAHouseShapeRules` setting | Default |
| --- | --- |
| `Yard` | 150 cm |
| `SmallestShare` | 0.7 |
| `LargestHouse` | 1400 cm |
| `LowestWall` / `HighestWall` | 260 / 380 cm |
| `LowestPitch` / `HighestPitch` | 32 / 48 degrees |
| `FootingDepth` | 150 cm |

A structure with pieces that nobody has started (`Staked` or progress step 0) is drawn as stakes and lines round the whole plot (`MakePlotStakes`).

---

## How it works

### Classes and files

| Piece | File | Role |
| --- | --- | --- |
| `FDAStructureId`, `EDAStructureState`, `EDAStructureOwnerKind`, `EDAStructureResult`, `FDAStructureRequest`, `FDAStructureView`, `EDAPartKind`, `EDAPartMaterial`, `FDAStructurePart` | [DAStructureTypes.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Public/DAStructureTypes.h) | Plain types. |
| `FDAStructureLedger`, `FDAStructureLimits`, `FDAFootprint`, `FDAStructureRecord` | [DAStructureLedger.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Public/DAStructureLedger.h) | Every structure and every rule about changing one. Plain data: no world, no actors, no clock (time is passed in). |
| `FDAStructureParts`, `FDAPartRules`, `FDAPartCost` | [DAStructureParts.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Public/DAStructureParts.h) | Piece placement, support and cost. |
| `FDAPartList`, `FDAPartChunk` | [DAPartList.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Public/DAPartList.h) | Packing pieces for the network. |
| `FDAPartShape`, `EDAKitFit` | [DAPartShape.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Public/DAPartShape.h) | Piece placement in space, boxes, kit mesh fitting, visibility. |
| `FDAStructureShape`, `FDAStructureLooks`, `FDAHouseShapeRules`, `FDAShapeBox`, `EDAShapeLook` | [DAStructureShape.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Public/DAStructureShape.h) | The plain house and plot stakes. |
| `UDAStructureSubsystem` | [DAStructureSubsystem.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Public/DAStructureSubsystem.h) | Server-only world subsystem owning the one live ledger. |
| `ADAStructureActor` | [DAStructureActor.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Public/DAStructureActor.h) | One replicated, sleeping actor per structure that builds boxes and kit meshes. |
| `UDAStructureSettings`, `FDAKitMesh`, `FDAShapePaint` | [DAStructureSettings.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Public/DAStructureSettings.h) | Project Settings > Game > DarkAge Building. |
| `DAStructurePersistence` | [DAStructurePersistence.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Public/DAStructurePersistence.h) | The `DAStructures` world section. |
| `FDATestCastle` | [DATestCastle.h](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Private/DATestCastle.h) (private) | A made-up castle for measuring load. Not a design for the game's castles. |

### `UDAStructureSubsystem` (server)

- Created only for game worlds that are not clients. `GetServer` returns null on clients. Nothing in it can be reached from an RPC: callers are other server systems.
- At begin play it copies `Limits` and `Parts` from the settings into the ledger and registers the `DAStructures` world section.
- **`IsReady()`**: true once saved structures are loaded, or saving is disabled. Every change before that returns `NotReady`. If the saved section could not be read, the subsystem stays not ready for good (`bLoadRefused`), so nothing is built over a world it could not read. `NotReady` never means "no buildings": try again later.
- **Clock**: `StakedAt` and `StateChangedAt` are world seconds from the clock installed with `SetWorldClock`. Without one, the fallback is the world's game time times `FallbackTimeRatio` (4), which starts from 0 again after a restart. `UDATownGrowthSubsystem` installs the simulation's saved clock (`DALivelihoodTime::GetWorldHours * 3600`).
- **Changes** (`SetProgress`, `DeliverMaterials`, `SetState`, `ChangeIntegrity`, `SetOwner`, `SetParts`) all go through one `Change` helper: check ready, find the record, apply on the ledger, and on `Ok` show the result and broadcast `OnStructureChanged(View, OldState)`. A new structure broadcasts with `OldState` equal to its state. Structures loaded from the save are not announced.
- **Reads**: `Find`, `FindByKey`, `GetInRegion` (in ID order), `IsFootprintClear`, `GetLedger`.
- **`Show`** spawns an `ADAStructureActor` (transient, always spawned) at the plot's transform the first time, sets its net cull distance to `VisibleDistance`, and hands it the looks and, when new, the pieces.
- `ClearStructure` removes the record and destroys its actor.

### `ADAStructureActor` (server and clients)

- `NotPlaceable`, `NotBlueprintable`, `Transient`: never saved and never placed by hand. The record in the subsystem is the truth.
- Replicated with `DORM_DormantAll`, update frequency 2 Hz (min 0.5 Hz). `SetStructure` wakes it (`FlushNetDormancy`) only when the looks or pieces actually change.
- Replicates `Looks` (`FDAStructureLooks`) and `PartChunks` (`TArray<FDAPartChunk>`). The piece list is sent once, when a player comes near; while the building rises only the looks change, and each machine works out which pieces are up.
- `Rebuild` waits until the number of unpacked pieces matches `Looks.NumParts` (looks and pieces arrive one after the other).
- Drawing: one `UInstancedStaticMeshComponent` per `EDAShapeLook` (Stone, Timber, Plaster, Thatch) for plain boxes, seen and solid; a `Solid` component for unseen boxes under pieces that have a kit mesh; and one instanced component per kit mesh, seen but not solid. Boxes use the engine cube (100 cm).
- Staked structures have no collision, so people walk through a marked-out plot.
- Kit meshes load asynchronously (`LoadKit`, `UAssetManager::GetStreamableManager`). Until they arrive, or if they are missing, pieces are drawn as flat-coloured boxes; when they arrive, the structure rebuilds. The dedicated server never draws kit meshes.
- `FDAStructureDrawStats` counts shown pieces, pieces without a mesh, boxes, mesh copies and build time, for `DA.Building.Measure`.

### Sending pieces (`FDAPartList`)

- Each piece packs into **4 bytes**: kind (4 bits), material (2 bits), turn (2 bits), X, Y and Z (one byte each). Health and build order stay on the server.
- Pieces are sorted by `BuildOrder` (stable) and packed into chunks of **512** (`PiecesPerChunk`), because one replicated array may hold at most 2,048 entries.
- Unpacking drops the whole list if any entry has an unknown kind or material.
- 3,000 pieces are about 12 KB, plus engine overhead.

### Kit meshes (`UDAStructureSettings::Kit`)

The first `FDAKitMesh` entry whose kind and material fit a piece is used. A mesh is stretched to fill its piece (`EDAKitFit::Piece`), so its pivot does not matter, but its front (or the low side of a slope) must be its **+Y**. Defaults point at `/Game/Medieval_Environment/Medieval_Houses_Vol2/Meshes/SM_MH_02_*`:

| Kind | Stone | Timber | Thatch |
| --- | --- | --- | --- |
| Foundation | `Stone_Floor_02` | `Wood_Floor_03` | none |
| Floor | `Stone_Floor_01` | `Wood_Floor_03` | none |
| Wall | `Stone_Wall_01` | `Wood_Wall_01` | none |
| Window | `Stone_Wall_Window_01` | `Wood_Wall_Window_01` | none |
| Doorway | `Stone_Wall_Door_01` | `Wood_Wall_Door_01` | none |
| Fence | none | `Wood_GuardRail_03` | none |
| Battlement | `Stone_Wall_01` (`EachBox`) | `Wood_Wall_01` (`EachBox`) | none |
| Pillar | `Stone_Wall_Buttress_01` | `Wood_Pillar_02` | none |
| Stairs | `Stone_Stairs_02` (`ThreeFlights`) | `Wood_Stairs_04` (`ThreeFlights`) | none |
| Roof | `Slate_Roof_01` | `Slate_Roof_01` | `Thatch_Roof_01` |

`EachBox` puts one copy per box of the piece (a battlement made of squeezed wall meshes); `ThreeFlights` stacks three copies, because the kit's stairs climb a third of a storey. The kit has no battlements or stone pillars, hence those stand-ins.

The kit is a bought pack and is not in git. Nothing on a map refers to these meshes, so a packaged game needs `/Game/Medieval_Environment/Medieval_Houses_Vol2/Meshes` added to "Additional Asset Directories to Cook", or it will show boxes.

### Town plots (in `DALivelihoods`)

`UDATownGrowthSubsystem` ([DATownGrowthSubsystem.h](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Towns/DATownGrowthSubsystem.h)) is the first real caller. It remembers nothing itself: every plot is looked up by its caller key. At begin play it installs the simulation clock on the structure subsystem and, if `bTownsBuild` (Town settings) is on, reads road directions from `Data/World/sundered_reach_sites.json` and listens for the daily town count.

For each town, each day:

1. `FDATownPlotPlanner::PlanSites` lays out plot sites around the settlement on a grid, keyed `<Region>_Plot<east><north>` (e.g. `Region_town_01_Plot-2+1`), so new settings never swap plots.
2. `KeepFieldsClear` registers the town's market square (`<Region>_Market`, half size = the market area radius, at least 100 cm) and each of its farm fields (300 x 300 cm) as keep-clear areas.
3. Houses placed in the level count as standing, protected plots and are never touched.
4. For each site, an existing structure is read back by key; otherwise the nearest free site that `FindBuildingGround` accepts is the one candidate for staking (one stake a day). `FindBuildingGround` refuses sites on a road, plots that are not clear in the structure ledger, ground that is missing or slopes more than `MaxPlotSlope` (140 cm) between the centre and four corners, and anything solid to a walking pawn inside the plot; it sets the house at the highest corner.
5. `FDATownPlotPlanner::PlanDay` decides steps, which become ledger calls: Stake (`RequestStructure`, purpose `Home`, owner `Town` with the region as key, seed = CRC of the key), Build (`SetProgress`), Unstake and Clear (`ClearStructure`), Abandon (`SetState Derelict`), Reoccupy (`SetState Standing` or `Building`), Collapse (`SetState Ruined`). Refused steps are logged as warnings.

| Town plot rule (`FDATownPlotRules`) | Default |
| --- | --- |
| `PlotHalfExtent` | (550, 500) cm |
| `PlotSpacing` | 1700 cm |
| `OpenMiddle` | 1500 cm open ground round the town's heart |
| `RoadHalfWidth` | 300 cm |
| `BuildersPerSite` | 3 |
| `BuildDays` | 4 world days for a full crew |
| `ThrivingExtra` | 0.5 (a thriving town builds 50 % more than it needs) |
| `SpareBuildings` | 1 |
| `RuinAfterDays` | 20 world days derelict before it falls in |

No materials are used by towns yet. See [Living Towns](Living-Towns) for the town count and planner.

---

## Server authority and replication

- The ledger and subsystem exist only on the server. No RPC reaches them. Clients only receive `ADAStructureActor` looks and piece chunks.
- Structure actors are relevant within `VisibleDistance` (default 60000 cm = 600 m) and sleep on the network until a change.
- Server and clients build the same collision boxes from the same replicated data, so movement agrees without sending collision.
- Changes made while loading a save are not announced through `OnStructureChanged`.

---

## Data assets, settings and content

**Project Settings > Game > DarkAge Building** (`UDAStructureSettings`). The server reads the rules at begin play.

| Category | Setting | Default | Meaning |
| --- | --- | --- | --- |
| Limits | `Limits` (`FDAStructureLimits`) | see Limits table | |
| Pieces | `Parts` (`FDAPartRules`) | see Pieces table | |
| Pieces | `Kit` (`TArray<FDAKitMesh>`) | 20 entries, see kit table | Mesh per kind and material, with `Fit`. |
| House | `House` (`FDAHouseShapeRules`) | see plain house table | Server and clients must agree, because collision is built on both. |
| House | `Paints` (`TArray<FDAShapePaint>`) | Stone (0.16, 0.15, 0.14), Timber (0.07, 0.04, 0.02), Plaster (0.42, 0.36, 0.27), Thatch (0.24, 0.17, 0.07) | Flat colour or material per look. |
| Network | `VisibleDistance` | 60000 cm | Players this close are told about a structure. |
| Time | `FallbackTimeRatio` | 4.0 | World seconds per real second until `SetWorldClock` is called. |

`Config/DefaultGame.ini` does not override any of these on master. There are no building data assets.

### For callers (from the TDD)

- Use a stable `CallerKey` per plot. Asking again with a known key returns `AlreadyExists` and the same ID.
- `NotReady` means the world save is not loaded, or was refused. Try again later.
- `DeliverMaterials` returns what was accepted. Take only that from the giver.
- Register roads and fields with `RegisterKeepClear` at begin play. They are not saved.
- Call `SetWorldClock` with the simulation's saved clock at begin play.
- `bProtected` needs `bStartStanding`, and nobody can change such a structure afterwards.

---

## Saving

One world section in the server checkpoint (see [Server Persistence](Server-Persistence)):

| Section | Version | Holds |
| --- | --- | --- |
| `DAStructures` | 1 | `NextId`, then every structure in ID order: ID, caller key, purpose, region, territory, owner kind and key, location (x, y, z), yaw as a quaternion's z and w, plot half extents, style, seed, bill, `bProtected`, `bStartStanding`, state, progress, integrity, delivered items, staked-at and state-changed-at times, and every piece (kind, material, turn, x, y, z, health, build order). |

Reading checks everything before applying anything, and a bad section changes nothing. It refuses: an unknown version, a bad count (at most 200000 structures and 20000 pieces per structure in the file), a rotation that is not a unit yaw, a repeated or non-increasing ID or an ID not below `NextId`, a repeated caller key, an unsound request, a state out of range, a progress that does not fit the state (Staked = 0, Building strictly between 0 and 1, Standing = 1, Derelict and Ruined above 0 up to 1), integrity outside 0..100, deliveries that exceed the bill, bad pieces, or extra bytes.

Limits in Project Settings are **not** checked on load: lowering one must never make an existing world unreadable. Keep-clear areas are not saved.

If the section is refused, the subsystem stays not ready (every change returns `NotReady`) and the saved section is kept as it is.

---

## Console and admin commands

All are development commands (`#if !UE_BUILD_SHIPPING`) in [DAStructureSubsystem.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Private/DAStructureSubsystem.cpp).

| Command | Where | What it does |
| --- | --- | --- |
| `DA.Building.ShowStates` | Server | Puts up 8 houses side by side 18 m in front of the first player, front facing them: stakes, progress 0.1, 0.35, 0.6, 0.9, finished, boarded up, ruined. They are real structures and are saved. |
| `DA.Building.TestCastle [pieces=3000] [progress=1]` | Server | Builds the test castle (curtain wall, towers, gatehouse, keep, halls, paved yard; about 3,080 pieces at most, 13 cells from middle to outer wall) in front of the first player and logs how long checking and building took and the size sent to each player. A real, saved structure. |
| `DA.Building.Measure` | Server or client | Logs pieces received and shown, pieces without a kit mesh, boxes, mesh copies and the slowest build time on this machine, per piece-built structure and in total. |
| `DA.Building.ClearDebug` | Server | Removes every structure whose caller key starts with `Debug_` (made by the two commands above), and nothing else. It ruins them first (integrity -100) so they can be cleared. |

Measuring a castle (from the TDD): stand on open flat ground on a throwaway save with a second player as a client; run `DA.Building.TestCastle` on the server; run `DA.Building.Measure` on both; check `stat unit` with the castle in view and with your back to it, and `stat net` as the client walks up; then `DA.Building.ClearDebug`.

Town building has its own admin commands (`da town`, `da growtown` in development builds, per the CHANGELOG); see [Living Towns](Living-Towns) and [Admin Suite and Debugging](Admin-Suite-and-Debugging).

---

## Tests

Run `Automation RunTests DA.Building` (or `DA.` for everything). Files: [DAStructureTests.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Private/Tests/DAStructureTests.cpp), [DAPartTests.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DABuilding/Private/Tests/DAPartTests.cpp).

| Test | Covers |
| --- | --- |
| `DA.Building.Ledger.KeysAndIds` | Caller keys, `AlreadyExists`, IDs never reused. |
| `DA.Building.Ledger.Moves` | Allowed and refused state changes. |
| `DA.Building.Ledger.Deliveries` | Bill deliveries, accepted amounts, progress. |
| `DA.Building.Ledger.Protected` | Protected structures refuse every change. |
| `DA.Building.Ledger.Footprints` | Plot overlap and keep-clear areas. |
| `DA.Building.Ledger.Regions` | `GetInRegion`. |
| `DA.Building.Parts.Support` | The support rule. |
| `DA.Building.Parts.Placement` | Piece validation. |
| `DA.Building.Persistence.RoundTrip` | Save and load. |
| `DA.Building.Persistence.RefusesDamage` | Damaged sections are refused without change. |
| `DA.Building.Shape.House` | The plain house shape. |
| `DA.Building.Pieces.Sending` | Packing and unpacking piece lists. |
| `DA.Building.Pieces.Shape` | Piece boxes and kit mesh fitting. |
| `DA.Building.Pieces.Shown` | Which pieces show by progress and state. |
| `DA.Building.Pieces.TestCastle` | The test castle is valid and held up. |

Town plot tests are under `DA.Livelihoods.Towns.Plots`.

---

## Known gaps and open work

From the TDD and code:

- Player building (stake a homestead, build piece by piece, upkeep), NPCs building their own houses from templates and the town store, and Guild Keeps with daily sieges are on master. Castles beyond the test castle are not designed yet.
- Structures without pieces are still flat-coloured boxes (the plain house). Towns get kit houses when something gives them piece lists.
- Wall corners: walls end at the corner of the cell, so thick stone walls leave a small notch outside. Gable ends are open.
- Every change to a structure with pieces rebuilds all of it. Fine for slow building; damage to single pieces needs better. Piece `Health` is saved and validated but nothing changes it yet.
- The existing houses on the map are not structures, so plots do not avoid them (towns work around this with collision checks in `FindBuildingGround`).
- `FDAPartRules::Costs` is empty by default, so every piece costs `DefaultCostCount` (2) of its material's default item.
- NPC-built houses draw logs, planks and stone from the town store; houses raised by the older town growth pass still have no bill.
- Limits are starting guesses until a full town and a castle have been measured.

---

## Related pages

- [Living Towns](Living-Towns): town counts, growth and the plot planner.
- [Server Persistence](Server-Persistence): the checkpoint holding `DAStructures`.
- [Guild Territory and Sieges](Guild-Territory-and-Sieges): territories that structures can belong to.
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [Architecture and Modules](Architecture-and-Modules)
