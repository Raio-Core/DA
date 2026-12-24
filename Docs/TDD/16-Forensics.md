# Inspecting death sites

Players can read a place where someone died: how long ago, by what, whether the Rootrot was there, and which way
the killer went. The killer is never named. Everything is decided on the server; the client only shows the text.

## Pieces

| Piece | Module | What it does |
|---|---|---|
| `FDADeathRecord`, `FDADeathSiteLedger`, `FDAForensics` | DAGameplay | Plain data and pure wording (`Forensics/DAForensicsTypes.h`) |
| `UDADeathSiteSubsystem` | DAGameplay | Records deaths, follows the killer's trail, prunes, saves, answers inspections |
| `ADADeathMarker` | DAGameplay | A grave or bloodied ground to press E on |
| `DAForensicsPersistence` | DAGameplay | World section `DADeathSites` |
| `UDAEnemyForensicsSubsystem` | DAEncounters | What a creature kill looks like |
| `UDANpcDeathSiteRecorder` | DASimulation | NPC deaths become graves; gives the world clock |

## Recording

- Player deaths: from `UDAZoneRiskSubsystem::OnPlayerDiedNative`. A player killer's wielded weapon (from the server's
  item catalog) gives the wound and, at a sharp eye, the weapon family. A death with no killer (or one's own hand)
  reads as "hard to read".
- Creature kills: animals leave teeth, claws and paw prints; Bandits and outlaws leave steel and footprints; others
  are "neither man nor beast". A Rootrot-touched killer marks the body.
- NPC deaths: every `Died` event from the NPC simulation, with the NPC's name and calling, and the cause (killed,
  starved, old age). A player killer is found through the persistent person registry.
- Tracks: the killer is followed for a few points (`TrailPoints`, every `TrailPointIntervalSeconds`). The first time
  they are 6 m away, the bearing from the site is kept (north = +X, east = +Y, matching the minimap), and each point
  becomes a possible trail sign. If they stayed close: "no clear trail".
- Attackers: everyone who hurt the victim in the last `AttackerWindowSeconds` before a player death (NPC graves: unknown).
- Conditions at the time: the ground's softness (the physical material under the site), the killer's heft (heaviest
  armour worn; creatures a set value) and stealth (a skill, when one is set).
- Afterwards, every few seconds while a site is young: rain, storm and snow add washout, and each different person
  who walks within `TrafficRadius` adds traffic (players only, or every pawn).

## Reading

`ServerInspect` finds the site (the marker's record, the remains' record, or the nearest site within 4 m), builds
the text and sends it to that player alone as an interaction notice and a system chat line. Same inspector and same
site always read the same words, so asking again never re-rolls the fuzz.

### Tracking

`Skill_Tracking` (activity `Check.Track`) reads sites. A player's first look at a site trains it; harder sites count
as a bigger challenge and fresh ones teach more. Looking again at the same site teaches nothing.

Clarity (0..1) comes from all the factors at once (`FDAForensicReading::Compute`):

    Clarity = BaseClarity + SkillWeight x level/100 + FreshBonus
            - min(AgeCap, AgeWeight x age/AgeHorizon) - min(WashoutCap, WashoutWeight x rain hours)
            - min(TrafficCap, TrafficWeightPerPasser x passers) - DarknessWeight x (1 - light)
            - StealthWeight x stealth - RootrotWeight
            + SoftnessWeight x (2 x softness - 1) + HeftWeight x (2 x heft - 1)

Each detail appears from its own threshold (all designer settings; above 1 = never):

| Detail | Setting | Default |
|---|---|---|
| Exact time ("about 40 minutes ago") | `ExactTimeAt` | 0.5 |
| Weapon class ("an edged blade") | `WeaponClassAt` | 0.4 |
| Weapon family ("an axe") | `WeaponKindAt` | 0.75 |
| One attacker or more than one | `AttackersRoughAt` | 0.45 |
| Exact number of attackers | `AttackersExactAt` | 0.7 |
| Direction, four points (below: gone cold) | `DirectionAt` | 0.3 |
| Eight points | `FineDirectionAt` | 0.55 |
| How far the trail runs, in paces | `DistanceAt` | 0.6 |
| Trail signs only the reader sees | `TrailSignsAt` | 0.8 |

The age reads off by up to `MaxAgeFuzz` (30%) at clarity 0 and not at all at 1. Ground softness comes from a table of
physical-material names (`SurfaceSoftness`, default snow, mud, sand, dirt, grass, wood, gravel, stone, rock); heft
from a value per armour class. Weather wash per world hour: fog 0, rain 1, storm 2.5, snow 1.5. Light has a floor
(`LightFloor`) so night is hard, not blind.

Trail signs (`ADATrailSign`) spawn at the trail points for that reader alone (owner-only relevance) and vanish after
`TrailSignLifetimeSeconds`. Give a Blueprint a mesh or decal and set `TrailSignClass`.

Turning `bUseFactorReading` off goes back to the single precision from PR 70 (level only).

## Lifetimes and markers

All times are world seconds from the simulation's clock (server time x 4 before it runs). A player's site lasts 6
world hours, an NPC's grave 14 world days; at most 2048 sites, oldest first. A marker stands wherever there is no loot
container: graves, deaths that dropped nothing, and remains once emptied or crumbled. Remains never survive a restart,
so every loaded player site reads as remains gone.

## Config

Project Settings > Game > DarkAge Forensics (`UDAForensicsSettings`): `bUseFactorReading`, `TrackingSkillId`
(`Skill_Tracking`), `AttackerWindowSeconds`, `ExposureSampleSeconds`, `ExposureMaxAgeHours`, `bTrailSigns`, and every
weight, cap, threshold and table above (`Tuning`).

`[/Script/DAGameplay.DADeathSiteSubsystem]`: `MarkerClass`, `TrailSignClass`, `BasePrecision` (old reading only),
`PlayerSiteLifetimeSeconds`, `NpcGraveLifetimeSeconds`, `TrackLifetimeSeconds` (old reading only), `InspectRadius`,
`MinTrackDistance`, `MaxRecords`, `FallbackTimeRatio`.

`[/Script/DASimulation.DANpcDeathSiteRecorder]`: `WeatherRegion` (None = the first region with weather).

## Open questions

- Weather comes from one region (`WeatherRegion`, or the first one) for every site, until sites know their region.
- No stealth skill exists yet, so `StealthSkillId` is empty and killers count as not stealthy.
- NPC graves don't know their attackers (the NPC simulation reports only the killer).
- Graves can't be rebuilt from NPC records if the section is lost: records don't keep where an NPC died.
- Markers have no mesh until a Blueprint is set; the bare marker is an invisible sphere the prompt finds.
