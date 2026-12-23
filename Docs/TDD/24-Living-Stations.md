# Living stations: firelight, flames, smoke and sound

Crafting stations are the busiest places in a town, so they should look and sound alive: the forge glows and flickers,
embers rise and the anvil rings now and then; the hearth crackles and its smoke drifts up; flies hang over the tannery;
a saw rasps at the workbench. This page covers how that is added on top of the placeholder art (PR 186) without
touching crafting, prompts, collision or the server.

## What ships and what the script adds

| Part | Needs an asset? | Ships in code | Added by `dress_stations.py` |
| --- | --- | --- | --- |
| Flickering point light | No | Forge (orange, 60 cd, 10 m) and hearth (45 cd, 8.5 m) | Any light changes in `Data/Art/station_life.json` |
| Glow on the station's own material | No (uses the pack mesh's material) | No | Yes, when the station mesh has a scalar parameter like `EmissiveStrength` or `Glow` |
| Flames, embers, smoke, flies | Niagara system or Cascade particle system | No | Yes, best match per role |
| Crackle, bellows, fly buzz (loops) | Sound wave, cue or MetaSound | No | Yes |
| Anvil strike, saw, pot bubbling (now and then) | Sound | No | Yes, every few seconds within a range |

So a fresh clone with no packs already gets lit forges and hearths; the rest comes from the packs on the PC that has them.

## How it works in play

`UDAStationLifeSubsystem` (DAGameplay) starts at begin play in game and play-in-editor, on clients and listen servers.
A dedicated server skips it. One frame after each actor appears (so replicated station tags have arrived, and after
the placeholder swap has drawn the pack mesh) it picks the most specific row of Project Settings > Game >
**DarkAge Living Stations** (`UDAStationLifeSettings::Stations`), the same way as placeholder art: a row with a property
match (`StationTag` contains `Station.Forge`) beats one without, and a child class beats its parent.

For the chosen row it adds transient child components to the station's root, with no collision:

- a movable point light (no shadows unless the row asks), drawn only within `MaxDistance` (60 m by default);
- each effect, at its anchor, scaled in the world so a stretched engine cube never stretches a flame;
- each sound: loops start at a random point and are started again if they end (many pack crackles do not loop on
  their own) and stopped beyond `MaxDistance` to free the voice; accents play once every `EverySeconds.X` to `.Y`
  seconds while a player is near, starting at a random point in the wait so a street of forges never rings at once;
- dynamic material instances for the glow, only on drawn meshes whose material has the parameter.

Twenty times a second it updates stations near the camera: the light's intensity follows a smooth, seeded flicker
(`FDAStationLifeRules::Flicker`, a different pattern per station so two forges never pulse together), and the glow
parameter follows the same value. In Simulate there is no player camera, so every station counts as near (screenshot
tours see the light).

Anchors are measured on everything the station draws (`Origin`, `Floor`, `Middle`, `Top` of its bounds), then the
row's offset is added in the station's own axes. Effects from Niagara are started through the Niagara component class
found by name, and Cascade the same way, so DAGameplay needs no new module dependency and a machine with Niagara off
just shows no flames.

## Running the script (on the PC with the packs)

1. Build and run the tests (block below). Run `dress_placeholders.py scan` first if you have not, so the glow can be
   found on the station mesh it picked.
2. Output Log, Python:
   `py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_stations.py" scan`
   It ranks every Niagara system, particle system and sound under `/Game` for each role and writes
   `Saved/DarkAgeArt/station_life_review.md` and `.json`. It changes nothing.
3. Read the `.md`. To pick another asset, paste its path into `chosen` in the `.json`, or `""` to leave a part out.
   Anchors, offsets, scale, volume and `every` are there too.
4. `py "D:/Work Station/Projects/UE/DA/scripts/editor/dress_stations.py" apply`
   Writes the rows to `Config/DefaultGame.ini`.
5. Play in editor, stand by a forge and a hearth. Tweak a row in Project Settings and play again.
   `reset` puts the two shipped lights back.

Words, anchors and timings live in `Data/Art/station_life.json`, so better matches need no code. Sounds rank higher
when their name says `loop`, `lp` or `amb` for a loop role.

### What to commit afterwards

- `Config/DefaultGame.ini` (the rows). Many open PRs touch this file, so commit it after they merge.
- Nothing from the packs. When packaging, add the pack folders the rows name to Project Settings > Packaging >
  Additional Asset Directories to Cook, as for placeholder art.

## Tuning without the script

Project Settings > Game > DarkAge Living Stations:

| Field | Meaning |
| --- | --- |
| `bEnabled` | off turns the whole system off |
| `MaxDistance` | lights are drawn, glows updated and accents played only within this distance of the camera |
| `Stations[].Light` | colour, intensity (cd), radius, source radius, flicker amount (0 to 1) and speed, anchor, offset, shadows |
| `Stations[].Effects[]` | asset, anchor, offset, world scale |
| `Stations[].Sounds[]` | asset, optional attenuation asset (else it fades over `FalloffDistance`), volume, `EverySeconds` (0, 0 = loop), anchor, offset |
| `Stations[].Glow` | material scalar parameter and the strength it swings around |

## Build and test

```powershell
cd "D:\Work Station\Projects\UE\DA"
& "D:\Game Engines\UE_5.9\Engine\Build\BatchFiles\Build.bat" DAEditor Win64 Development "-Project=D:\Work Station\Projects\UE\DA\DA.uproject" -WaitMutex -NoHotReload
& "D:\Game Engines\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.;Quit" -unattended -nopause -nosplash -NullRHI -nosound -stdout -TestExit="Automation Test Queue Empty"
```

New tests are under `DA.Gameplay.Art.StationLife` (flicker range, smoothness and seeds, anchors, accent timing, the
shipped defaults). The script's ranking can be checked without Unreal: `python scripts/editor/dress_stations.py selftest`.
