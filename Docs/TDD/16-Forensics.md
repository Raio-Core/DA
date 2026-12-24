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
- Tracks: the killer is checked 15, 30 and 45 real seconds after the kill. The first time they are 6 m away, the
  bearing from the site is kept (north = +X, east = +Y, matching the minimap). If they stayed close: "no clear trail".

## Reading

`ServerInspect` finds the site (the marker's record, the remains' record, or the nearest site within 4 m), builds
the text and sends it to that player alone as an interaction notice and a system chat line. Same inspector and same
site always read the same words, so asking again never re-rolls the fuzz.

Precision (0..1) decides the detail:

| Precision | Age | Wound | Tracks |
|---|---|---|---|
| below 0.4 | "within the hour", "some days ago" | "deep cuts", "heavy blows" | four points |
| 0.4 to 0.5 | same | "an edged blade" | four points |
| 0.5 to 0.75 | "about 40 minutes ago" | "an edged blade" | eight points |
| 0.75 and up | same | "an axe", "a sword", "arrows, loosed from some way off" | eight points |

Ages are fuzzed by up to 30% at precision 0 and not at all at 1. Tracks stay readable for 3 world hours at precision
0.5 (1.5 to 4.5 hours across the range), then read as "gone cold".

## Lifetimes and markers

All times are world seconds from the simulation's clock (server time x 4 before it runs). A player's site lasts 6
world hours, an NPC's grave 14 world days; at most 2048 sites, oldest first. A marker stands wherever there is no loot
container: graves, deaths that dropped nothing, and remains once emptied or crumbled. Remains never survive a restart,
so every loaded player site reads as remains gone.

## Config

`[/Script/DAGameplay.DADeathSiteSubsystem]`: `MarkerClass` (give a Blueprint a mesh), `PrecisionSkillId` (empty),
`BasePrecision` (0.5), `PlayerSiteLifetimeSeconds`, `NpcGraveLifetimeSeconds`, `TrackLifetimeSeconds`,
`InspectRadius`, `MinTrackDistance`, `TrackSampleIntervalSeconds`, `MaxRecords`, `FallbackTimeRatio`.

## Open questions

- No skill fits precision yet, so everyone reads at 0.5. A Tracking skill trained by inspecting fresh sites would fit.
- Graves can't be rebuilt from NPC records if the section is lost: records don't keep where an NPC died.
- Markers have no mesh until a Blueprint is set; the bare marker is an invisible sphere the prompt finds.
