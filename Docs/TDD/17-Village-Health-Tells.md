# 17 — Village health tells

Players read a settlement from the road: chimney smoke, a ringing smithy, a turning mill, the parish bell, white crosses on
fouled wells and rotted fields, a salt ring on the Rootrot side, and crows over a dying parish. No UI panel.

## Flow

1. **Server** (`UDAVillageHealthSubsystem`, `DALivelihoods/VillageHealth`): every `PassSeconds` (default 5 s) it reads each
   placed `ADASettlement`'s region:
   - NPC simulation: living, hungry, starving, average fed level, crafters and smiths at work, grain held (the farm crops'
     yield items), deaths (all and within `RecentWorldHours`), and distinct recent Killed/Assaulted/Robbed facts that the
     region's living NPCs remember happening there (so rumour counts, unwitnessed crime does not).
   - Farms: plots in growth; crops that rotted unharvested (from `CropRotted` farm events, until resown or out of the window).
   - Rootrot: living Rootrot-touched enemies within `Radius x RootrotRadiusScale`.
   - `FDAVillageHealthMath::Compute` turns counts into 0–255 levels; work levels are smoothed (`ActivitySmoothing`) so smoke
     does not flicker as NPCs start and stop work.
   - Markers: salt ring on the edge toward the nearest Rootrot creature (Rootrot ≥ `SaltRingAtRootrot`), a cross on each
     rotted field, and any set through `SetMarker` (fouled wells). At most `MaxMarkers`.
2. **Replication**: `ADAVillageHealthState` (always relevant, 1 Hz) holds a fast array of `FDAVillageHealth`, so only changed
   settlements are sent. Read-only on clients.
3. **Client** (`UDAVillageTellsSubsystem`, never on a dedicated server): every `ClientRefreshSeconds`
   - drives placed `ADAVillageTellAnchor` actors (Hearth, Smithy, Workshop, Mill, Bell);
   - tolls bells once per rise in `DeadTotal` (silent the first time a settlement is seen, so no funerals on login);
   - spawns/moves/removes transient `ADAVillageMarkerActor` crosses and rings, snapped to the ground;
   - gives `UDAAmbientWildlifeSubsystem` one crow attractor per settlement at or above `CrowDistressThreshold`. Bird count
     follows `FDACrowAttraction::DensityAt` (calm country quieter, dying parish busier) and new flocks prefer to land there.
     With no attractors ever set, birds behave exactly as before.

Authority: the server only reads the simulation; nothing here creates, moves or removes items, coin or NPCs, and no client
input reaches it.

## Editor setup (needs assets)

- Place `ADAVillageTellAnchor` Blueprint children at chimneys, smithies, workshops, mills and bell towers. Leave
  Settlement Region empty to follow the nearest settlement.
- Smoke: add a Niagara component that reads the float user parameter `Intensity` (0–1). It is switched off below
  `ActiveThreshold`. TODO(art): smoke systems.
- Mill: add a Rotating Movement component; its rate is scaled by the mill level.
- Bell: set Toll Sound and Toll Attenuation. TODO(art): bell sound.
- Markers: Project Settings > DarkAge Village Health > Cross Mesh and Salt Ring Mesh. Empty = grey-box cubes and a flat
  cylinder. TODO(art): white wooden cross, salt ring.
- `OnIntensityChanged` and `OnBellToll` Blueprint events for anything else (sparks, sounds, crowd).

## Tests

`DA.Livelihoods.VillageHealth.*` (levels, smoothing, markers, bell, gathering from a real NPC simulation and farm plots),
`DA.Encounters.Wildlife.Crows.*` (density, where flocks land). Pure; no world.

## Open questions

- **Fuel**: there is no firewood stock in the simulation, so hearth smoke follows people and food only.
- **Wells**: no well simulation exists. `SetMarker` is the hook; markers set that way are not saved across a restart.
- **Rotted fields** are marked as blighted even when the cause is neglect, not the Rootrot. A Rootrot-blight source can
  feed the same marker later.
- **World Partition**: settlements and anchors that are not loaded on a client show nothing until they stream in.
