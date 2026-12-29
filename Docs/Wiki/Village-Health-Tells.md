# Village Health Tells

You can read how a settlement is doing from the road. Chimney smoke, the smithy, the workshop yards, the mill wheel and the parish bell follow what the NPC simulation says is really happening there. White crosses mark rotted fields and fouled wells, a ring of salt shows the side the Rootrot presses from, and crows gather over a parish in trouble. There is no UI panel for any of this.

The server only reads the simulation and turns it into a few levels per settlement. Clients turn those levels into effects. The code is in the `DALivelihoods` module under `VillageHealth/`, with the crow rules in `DAEncounters` under `Wildlife/`. The design doc is [`Docs/TDD/17-Village-Health-Tells.md`](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/17-Village-Health-Tells.md). It arrived with PR #67 and was built with PR #221. It has not been tried in a running game yet, and the effects, bell sound and marker meshes still need assigning in the editor.

---

## How it plays

1. **You see smoke from a distance.** House chimneys smoke when people are home and fed. A big, fed village smokes fully; a small one smokes less. A starving village keeps only a thin fire for warmth.
2. **The smithy and workshops show work.** Smithy smoke and ringing follow how many of the settlement's smiths are working right now. Workshop yards follow carpenters, smiths, tanners and cooks at work.
3. **The mill turns with the harvest.** The mill wheel turns faster when there is grain in store and fields in growth.
4. **The bell tolls for the dead.** Each new death in the settlement tolls the parish bell, a few times per burst. You do not hear funerals for old deaths when you first arrive or log in.
5. **Crosses and salt.** A white cross stands on each field whose crop rotted unharvested, and by any well that server code has marked fouled. When Rootrot creatures gather near, a salt ring goes down on the settlement's edge on their side.
6. **Crows.** A distressed settlement (hungry, recent deaths, known crime, Rootrot nearby) draws crows. Calm country is quieter than normal; a dying parish is busier, and new flocks prefer to land there.
7. **An abandoned village.** When everyone is dead, the chimneys go cold and the distress stays high, so crows keep coming.

---

## Rules and numbers

Tuning is in Project Settings > Game > **DarkAge Village Health** (`UDAVillageHealthSettings`, [`DAVillageHealthSettings.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/VillageHealth/DAVillageHealthSettings.h)). The rules themselves are C++.

### Server settings

| Field | Default | Meaning |
| --- | --- | --- |
| `bEnabled` | true | Off: no state is computed or replicated, and the world shows no tells |
| `PassSeconds` | 5 s | Real seconds between server passes (min 1) |
| `Rules` | see below | `FDAVillageHealthRules` |

### Level rules (`FDAVillageHealthRules`)

From [`DAVillageHealthTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/VillageHealth/DAVillageHealthTypes.h).

| Field | Default | Meaning |
| --- | --- | --- |
| `HungryBelow` | 0.3 | A living NPC whose Hunger need is below this counts as hungry |
| `HearthFullPopulation` | 8 | Living people for full hearth smoke |
| `StarvingHearth` | 0.15 | Hearth smoke left when everyone is starving |
| `GrainPerPersonFull` | 4 | Grain units per living person for a full mill (grain = the farm crops' yield items) |
| `MillStoreShare` | 0.7 | Share of the mill level from grain in store; the rest from fields in growth |
| `RecentWorldHours` | 72 | World hours a death, crime or rotted field counts as recent |
| `DeathsForFull` | 3 | Recent deaths for full death distress |
| `CrimesForFull` | 4 | Distinct recent known crimes for full crime |
| `CrimeMinConfidence` | 0.3 | A memory must be at least this sure to count as a known crime |
| `RootrotForFull` | 6 | Living Rootrot creatures nearby for full Rootrot |
| `RootrotRadiusScale` | 2.5 | Rootrot counts within the settlement radius times this |
| `SaltRingAtRootrot` | 0.34 | Rootrot level at which a salt ring goes down |
| `HungerWeight` | 0.35 | Distress weight (weights are normalised) |
| `DeathWeight` | 0.25 | Distress weight |
| `CrimeWeight` | 0.15 | Distress weight |
| `RootrotWeight` | 0.25 | Distress weight |
| `AbandonedDistress` | 0.8 | Distress of a village whose people are all dead |
| `ActivitySmoothing` | 0.3 | How far each pass moves the work levels toward what it sees (1 = no smoothing) |
| `MaxMarkers` | 8 | Most markers one settlement shows: salt rings first, then wells, then fields |

### How the levels are worked out

From `FDAVillageHealthMath::Compute` ([`DAVillageHealth.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Private/VillageHealth/DAVillageHealth.cpp)). All levels are 0 to 1.

```
fed       = average Hunger need of the living
hunger    = max(0.5 x hungry share + starving share, (HungryBelow - fed) / HungryBelow)
hearth    = min(1, living / HearthFullPopulation) x lerp(1, StarvingHearth, hunger)
smithy    = smiths working / smiths
workshop  = crafters working / crafters
store     = grain held / (living x GrainPerPersonFull)
fields    = plots growing or ripe / plots
mill      = MillStoreShare x store + (1 - MillStoreShare) x fields   (no plots: store only)
crime     = recent known crimes / CrimesForFull
rootrot   = Rootrot nearby / RootrotForFull
deaths    = recent deaths / DeathsForFull
distress  = weighted average of hunger, deaths, crime and rootrot
            (at least AbandonedDistress when nobody lives there but people did)
```

Hearth, smithy, workshop and mill are smoothed between passes so smoke does not flicker as NPCs start and stop work. Distress levels are not smoothed. A known crime is a distinct recent Killed, Assaulted or Robbed fact that the region's living NPCs remember happening there, so rumour counts and an unwitnessed crime does not.

### Client settings

| Field | Default | Meaning |
| --- | --- | --- |
| `ClientRefreshSeconds` | 1 s | Seconds between client refreshes of smoke, mills, markers and crows |
| `MaxTolls` | 5 | Most bell tolls for one burst of deaths |
| `TollIntervalSeconds` | 3 s | Seconds between tolls |
| `CrossMesh` | empty | Mesh for crosses; empty uses an engine cube |
| `SaltRingMesh` | empty | Mesh for salt rings; empty uses a flat cylinder |
| `CrowDistressThreshold` | 0.2 | Settlements at or above this distress draw flocks |
| `CalmCrowDensity` | 0.5 | Bird count far from distressed settlements, as a share of normal |
| `PeakCrowDensity` | 1.5 | Bird count over a fully distressed settlement, as a share of normal |
| `CrowRangeCm` | 15000 | A distressed settlement is felt this far beyond its radius |

### Tell anchor fields (`ADAVillageTellAnchor`)

| Field | Default | Meaning |
| --- | --- | --- |
| `TellKind` | Hearth | Hearth, Smithy, Workshop, Mill or Bell |
| `SettlementRegion` | empty | The settlement it follows; empty = the nearest settlement at begin play |
| `IntensityParameter` | `Intensity` | FX float parameter set to the level |
| `ActiveThreshold` | 0.05 | FX components switch off below this level |
| `TollSound` / `TollAttenuation` | none | Bell sound, played once per toll |

---

## How it works

| Piece | File | Job |
| --- | --- | --- |
| `FDAVillageHealthMath` | `DAVillageHealth.h/.cpp` | Pure rules: gathering counts, levels, smoothing, markers, bell tracker |
| `UDAVillageHealthSubsystem` | `DAVillageHealthSubsystem.h/.cpp` | Server world subsystem; runs a pass every `PassSeconds` |
| `ADAVillageHealthState` | `DAVillageHealthState.h/.cpp` | Replicated list of `FDAVillageHealth`, one per settlement |
| `UDAVillageTellsSubsystem` | `DAVillageTellsSubsystem.h/.cpp` | Client only; drives anchors, markers, bells and crows |
| `ADAVillageTellAnchor` | `DAVillageTellAnchor.h/.cpp` | Placed actor at a chimney, smithy, workshop, mill or bell tower |
| `ADAVillageMarkerActor` | `DAVillageMarkerActor.h/.cpp` | Transient cross or salt ring, spawned by clients |
| `FDACrowAttraction` | `DAEncounters/.../Wildlife/DACrowAttraction.h` | Crow density and where flocks land |

Data flow:

1. **Server pass.** For each placed `ADASettlement` the subsystem reads its region: living, hungry and starving NPCs, average fed level, crafters and smiths at work, grain held, deaths (all and recent), and recent known crimes. From the farms it reads plots in growth and crops that rotted unharvested (from `CropRotted` farm events, until resown or out of the window). It counts living Rootrot-touched enemies within the scaled radius.
2. **Markers.** A salt ring on the edge toward the nearest Rootrot creature, a cross on each rotted field, and any marker set through `SetMarker`. At most `MaxMarkers`.
3. **Replication.** The pass writes the list into `ADAVillageHealthState`.
4. **Client refresh.** Every `ClientRefreshSeconds` the client subsystem sets each anchor's level, spawns, moves or removes marker actors (snapped to the ground), tolls bells once per rise in a settlement's `DeadTotal`, and gives `UDAAmbientWildlifeSubsystem` one crow attractor per settlement at or above `CrowDistressThreshold`. With no attractors set, birds behave as before.

What each anchor kind reads:

| `TellKind` | Level |
| --- | --- |
| Hearth | `Hearth` |
| Smithy | `Smithy` |
| Workshop | `Workshop` |
| Mill | `Mill` (scales a Rotating Movement component's rate) |
| Bell | none; tolls on new deaths |

Server functions on `UDAVillageHealthSubsystem` (Blueprint callable, category `DA|Village Health`):

- `SetMarker(SettlementRegion, Key, Kind, Location, DurationWorldHours)`: put a marker at a settlement. Same key replaces. Duration 0 means until cleared. This is the hook for a future well simulation.
- `ClearMarker(SettlementRegion, Key)`
- `GetVillageHealth(SettlementRegion, OutHealth)`: the last computed health.

Blueprint events on the anchor: `OnIntensityChanged(NewIntensity)` and `OnBellToll(TollNumber)`, for sparks, sounds or crowd noise.

---

## Server authority and replication

- The server only reads the simulation. Nothing here creates, moves or removes items, coin or NPCs, and no client input reaches it.
- `ADAVillageHealthState` is always relevant and updates at 1 Hz. It holds a fast array, so only changed settlements are sent. Levels are stored as bytes (0 to 255) to keep each update small. It is read-only on clients.
- `UDAVillageTellsSubsystem` is never created on a dedicated server. The server never reads the anchors.
- Settlements and anchors that are not streamed in on a client show nothing until they load.

---

## Data assets, settings and content

- **Settings:** Project Settings > Game > DarkAge Village Health.
- **No data assets.** Anchors are placed actors.

### Editor work still to do (needs assets)

No anchors, effects or meshes are in `Content` yet. On the PC:

| Anchor / item | What it needs |
| --- | --- |
| Hearth anchors (house chimneys) | A Blueprint child with a Niagara smoke system that reads the float user parameter `Intensity` (0 to 1) |
| Smithy anchors | Smoke system reading `Intensity`; sparks or ringing through `OnIntensityChanged` if wanted |
| Workshop anchors | Chimney smoke or yard effect reading `Intensity` |
| Mill anchors | A Rotating Movement component on the wheel (no new asset needed beyond the mill mesh) |
| Bell anchors | `TollSound` and `TollAttenuation` (a bell sound) |
| Cross marker | A white wooden cross mesh in `CrossMesh` (fields and wells) |
| Salt ring marker | A pale salt ring mesh in `SaltRingMesh` |

Place the anchors at chimneys, smithies, workshops, mills and bell towers in each settlement. Leave Settlement Region empty to follow the nearest settlement. Until meshes are set, markers show as grey-box shapes.

---

## Saving

Nothing here is saved. Every pass reads fresh from systems that save themselves (NPC simulation, farms, enemies). Markers set through `SetMarker` are lost on a server restart.

---

## Tests

Pure tests, no world:

- `DA.Livelihoods.VillageHealth.Levels`
- `DA.Livelihoods.VillageHealth.Smoothing`
- `DA.Livelihoods.VillageHealth.Markers`
- `DA.Livelihoods.VillageHealth.Bell`
- `DA.Livelihoods.VillageHealth.Gather` (from a real NPC simulation and farm plots)
- `DA.Encounters.Wildlife.Crows.Density`
- `DA.Encounters.Wildlife.Crows.FlockCentre`

---

## Known gaps and open work

- **Art.** Smoke systems, bell sound, cross and salt ring meshes are `TODO(art)` in the code, and no anchors are placed yet.
- **Fuel.** The simulation has no firewood stock, so hearth smoke follows people and food only.
- **Wells.** No well simulation exists. `SetMarker` is the hook, and markers set that way are not saved across a restart.
- **Rotted fields** are marked as blighted even when the cause is neglect, not the Rootrot. A Rootrot blight source could feed the same marker later.
- **World Partition.** Settlements and anchors not loaded on a client show nothing until they stream in.
- Not yet tried in a running game or with several players.

---

## Related pages

- [Living Towns](Living-Towns)
- [NPC Simulation](NPC-Simulation)
- [NPC Memory, Rumour and Family](NPC-Memory-Rumour-and-Family)
- [Farms and Food](Farms-and-Food)
- [Wildlife and Animals](Wildlife-and-Animals)
- [Enemies, Bosses and Spawns](Enemies-Bosses-and-Spawns)
- [Placeholder and Living Art](Placeholder-and-Living-Art)
- [Audio](Audio)
