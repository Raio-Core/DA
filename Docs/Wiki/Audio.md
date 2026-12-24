# Audio

DarkAge's world sound lives in the `DAAudio` module: ambience that follows the place, the time of day, the season and the weather; one-off sounds such as thunder, crows and songbirds; and music chosen by mood, with fight music that cuts in when an enemy near you attacks or is hurt. The module is **client-only** (`"Type": "ClientOnly"` in `DA.uproject`; in the DA, DAClient and DAEditor targets, not DAServer). It only reads the world and sends nothing over the network, so each player hears their own surroundings and the server is never involved. Which sound plays when is data (`Content/DarkAge/Data/Audio.json`), and the sound packs themselves are bought and stay out of git, so any of them may be missing on a machine and the rest still plays.

Source: [Source/DAAudio](https://github.com/Raio-Core/DA/blob/master/Source/DAAudio). Design note: [Docs/TDD/15-Audio.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/15-Audio.md).

---

## How it plays

1. Stand in the open country by day: woods and fields ambience, birdsong in spring and summer, the odd crow or songbird somewhere around you.
2. Walk towards a settlement: as you cross its radius plus `TownFadeDistance` (40 m), the town loop rises and the country loops fall. Rain over a town adds rain on roofs.
3. Night falls: crickets (summer and autumn), the night-country loop; the current music track is allowed to finish rather than being cut.
4. Weather turns: wind and rain loops rise with the weather's strength; birds and crickets hush in rain or snow; thunderclaps come while there is lightning.
5. A bandit near you starts an attack: combat music starts at once (1.5 s fade up) and the ambience ducks to 60 percent. About 12 seconds after the last blow or attack, calm returns. Shooting a deer does not start fight music; an animal that attacks you does.
6. A boss fight plays the Boss mood; when the boss dies its music may end at once rather than linger.
7. Between calm tracks there are 45 to 120 seconds of quiet, so the music stays noticeable.

---

## Rules and numbers

### Project Settings > Game > DarkAge Audio (`UDAAudioSettings`)

Saved to `Config/DefaultGame.ini` ([DAAudioSettings.h](https://github.com/Raio-Core/DA/blob/master/Source/DAAudio/Public/DAAudioSettings.h)).

| Category | Setting | Default | Meaning |
|---|---|---|---|
| Ambience | `bAmbienceEnabled` | true | |
| Ambience | `AmbienceVolume` | 0.7 (0 to 2) | The mix, before the player's ambience slider |
| Ambience | `AmbienceFadeSeconds` | 5 s | How long a sound of the surroundings takes to come and go, and how far a loop overlaps itself |
| Ambience | `TownFadeDistance` | 4000 cm | Town sounds fade out over this distance beyond a settlement's radius |
| Ambience | `OneShotFalloff` | 8000 cm | How far away a directional one-off (a crow, an owl) can be heard |
| Music | `bMusicEnabled` | true | |
| Music | `MusicVolume` | 0.5 (0 to 2) | The mix, before the player's music slider |
| Music | `AmbienceInFights` | 0.6 (0 to 1) | Ambience is multiplied by this while fight music plays |
| Music | `Music` (`FDAMusicRules`) | see below | |

### Music rules (`FDAMusicRules`, [DAMusic.h](https://github.com/Raio-Core/DA/blob/master/Source/DAAudio/Public/DAMusic.h))

| Setting | Default | Meaning |
|---|---|---|
| `QuietMin` / `QuietMax` | 45 s / 120 s | Silence between calm tracks, random in range |
| `ArrivalQuiet` | 5 s | Silence before the first track after arriving in the world or a new place |
| `SettleSeconds` | 6 s | A new place must last this long before the music changes (fights ignore it) |
| `FadeSeconds` | 4 s | Fade when one track gives way to another |
| `FightFadeSeconds` | 1.5 s | Fade up into fight music, and between its loops |
| `FightLingerSeconds` | 12 s | Fight music goes on this long after the last blow or attack |
| `FightRadius` | 3000 cm | Fights farther away do not count |

### Moods (`EDAMusicMood`)

`FDAMusicDirector::ChooseMood(bBoss, bFight, Town, Daylight, bWilds)`:

1. Boss fight: **Boss**.
2. Any fight: **Combat**.
3. Night is `Daylight < 0.35`.
4. `Town >= 0.5`: **Town** by day, **TownNight** by night.
5. In a full-loot zone: **Wilds** (day or night).
6. Otherwise **Explore** by day, **ExploreNight** by night.

A mood with no installed track borrows from a stand-in (`FDAMusicDirector::Fallback`): Boss uses Combat; TownNight uses Town; Town uses Explore; Wilds uses ExploreNight; ExploreNight uses Explore. Combat and Explore end the line ("better silence than a village tune in a fight").

Day and night versions of one place share a group (`PlaceGroup`: Explore/ExploreNight = 0, Town/TownNight = 1, Wilds = 2, Combat = 3, Boss = 4). Changing mood within a group lets the current track finish; changing group stops it and waits `ArrivalQuiet` (or a rolled quiet after a fight) before the next. A fight track that fails to load is retried every 0.5 s (`FightRetrySeconds`).

### Fights (`FDAFightMemory`)

Every 0.5 s the subsystem looks at each `ADAEnemyCharacter` within `FightRadius` of the listener and records an `FDAEnemySighting`: the enemy's telegraph serial, health fraction, whether it is an animal (from its definition's `IsAnimal()`), whether it is an `ADABossCharacter`, and whether it is dead.

- A change in the telegraph serial (the enemy started an attack) counts as a fight.
- A drop in health counts as a fight, **except for animals** (wounding a deer is a hunt).
- The first sight of an enemy never counts.
- A boss counts as a boss fight; when a boss is seen dying, the boss fight ends at once.
- Enemies not seen for 30 s are forgotten.

`IsFighting(Now, FightLingerSeconds)` is true for 12 s after the last fight event.

### Ambience presence (`FDASoundscape::Presence`)

Each rule's loudness is the product of its conditions, each 0 to 1, then times its `Volume`:

| Condition | Factor |
|---|---|
| `Time` Day | `Daylight` |
| `Time` Night | `1 - Daylight` |
| `Time` Twilight | `4 x Daylight x (1 - Daylight)` (loudest at sunrise and sunset) |
| `Weather` Rain / Snow / Wind / Fog / Lightning | That part of the weather's look, 0 to 1 |
| `Place` Town | `Town` (1 inside a settlement, fading to 0 outside) |
| `Place` Country | `1 - Town` |
| `Place` Wilds | `1 - Town` in a full-loot zone, else 0 |
| `Seasons` | 0 outside the listed seasons |
| `WeatherHush` | `1 - WeatherHush x max(Rain, Snow)` (1 = silent in a downpour) |

So a sound marked Night and Country is loudest at midnight in the fields and fades towards dawn and towards the village.

Town presence: `TownPresence(Distance, Radius, FadeDistance) = 1 - SmoothStep(Radius, Radius + FadeDistance, Distance)`, taken as the maximum over **every** `ADASettlement` (a big town reaches farther than a hamlet next to it).

### Loops and cross-fades

- Each ambience rule has a layer with usually one voice, two while a loop crosses into its next round. A new voice starts when the old one is within its fade-out, so recordings without a clean loop point still sound seamless.
- `FDASoundscape::Envelope(Age, Remaining, FadeIn, FadeOut) = sin(In x pi/2) x sin(Out x pi/2)`: equal power, so two crossing voices keep an even loudness.
- The first voice of a layer starts at a random point (up to 70 percent into the sound) so it is not the same each time.
- A layer below presence 0.02 (`SilentPresence`) starts no voice; a sound that fails to load is retried after 10 s (`RetrySeconds`).
- Ambience volume: `AmbienceVolume x player's Ambience slider x duck`, where the duck eases towards `AmbienceInFights` while fight music plays.

### One-off sounds

- Each one-shot rule has a timer, first rolled between 0 and `IntervalMax`, then between `IntervalMin` and `IntervalMax`.
- When it fires, the sound plays only if a random number is below the rule's presence: "half-met conditions mean half as often, not half as loud".
- Volume is `Volume x random(0.8, 1.0)`, pitch random(0.95, 1.05).
- With `DistanceMax > 0` the sound is placed at a random angle and distance (`DistanceMin` to `DistanceMax`) around the listener, 300 cm up, spatialised with a sphere attenuation (500 cm inner extent, `OneShotFalloff` falloff). Otherwise it plays in 2D.

---

## How it works

| Type | Kind | Role |
|---|---|---|
| `UDAAudioSubsystem` | `UTickableWorldSubsystem` | Plays ambience and music for the local player. Not created on a dedicated server or a non-game world; does nothing when the engine has no sound (`GEngine->UseSound()`). |
| `FDASoundscapeInput` | struct | The surroundings as numbers: `Daylight`, `Season`, `Rain`, `Snow`, `Wind`, `Fog`, `Lightning`, `Town`, `bWilds`. |
| `FDASoundscape` | pure functions | `Presence`, `TownPresence`, `Envelope`, `PickOther` (a random entry that is not the previous one). |
| `FDASoundRule` | struct | One ambience or one-shot rule: `Id`, `Time`, `Weather`, `Place`, `Seasons`, `WeatherHush`, `Volume`, `Sounds`, `IntervalMin/Max`, `DistanceMin/Max`. |
| `FDASoundLibrary` | struct | Ambience, OneShots and Music parsed from JSON, filtered to installed sounds. `Get()` reads once and caches. |
| `FDAMusicDirector` | class (pure) | Decides when music starts, stops and rests; returns `FDAMusicOrder` (`bStop`, `bStart`, `Mood`). |
| `FDAFightMemory` | class (pure) | Notices fights from enemy sightings. |
| `FDAAudioVolumes` | static | The player's volumes per `EDAAudioCategory` (Music, Ambience, Effects, Voice, Interface), clamped 0 to 1; non-finite input becomes 1. |

### Each frame

```mermaid
flowchart TD
    T[Tick] --> G{0.5 s since last gather?}
    G -- yes --> S[GatherSurroundings: sky, weather on screen, settlements, zone tier]
    S --> F[WatchFights: enemies within FightRadius]
    G -- no --> M
    F --> M[TickMusic: director order, start/stop/fade tracks]
    M --> A[TickAmbience: presence per rule, voices, cross-fades]
    A --> O[TickOneShots: timers, chance by presence, async load, play]
    O --> D{da.Audio.Debug 1?}
    D -- yes --> SD[ShowDebug on screen]
```

Where the surroundings come from:

- **Daylight and season**: `ADAWorldEnvironment::GetSkyState()` through `UDAWorldEnvironmentSubsystem`.
- **Weather**: the region an `ADASkyWeatherDriver` in the level shows, if that region is already in `GetWeatherRegions()` (asking for a new one would start weather there on the server); otherwise the first region, as the HUD clock does. It reads `FDAWeatherReport::Look` (`Rain`, `Snow`, `Wind`, `FogDensity`, `Lightning`).
- **Town**: every `ADASettlement`'s 2D distance and `GetRadius()`.
- **Wilds**: `UDAZoneRiskSubsystem::GetTierAt(Listener) == EDAZoneRiskTier::Full`.

All sounds load in the background through the asset manager's streamable manager (`RequestAsyncLoad`), so a big music file never stalls the game. Audio components are kept in a reused array.

### Volume chain

| Sound | Final volume |
|---|---|
| Ambience loops and one-offs | `UDAAudioSettings::AmbienceVolume x FDAAudioVolumes::Get(Ambience) x fight duck x rule volume x envelope` |
| Music | `UDAAudioSettings::MusicVolume x FDAAudioVolumes::Get(Music) x mood volume x envelope` |
| Everything in the game | `FApp::SetVolumeMultiplier(Master)` when no Master sound class is set |

The settings screen ([UI, HUD and Minimap](UI-HUD-and-Minimap)) saves the sliders in `UDAUIUserPrefs` and calls `DAUIAudio::Apply`, which:

1. sets the engine's master volume multiplier to the Master slider, unless Project Settings > DarkAge UI > Audio names a `MasterClass`;
2. calls `FDAAudioVolumes::Set` for Music, Ambience, Effects and Voice (DAAudio's own sounds follow at once, even with no sound assets set up);
3. if a `VolumeMix` is set, pushes it with a class override for each of `MasterClass`, `MusicClass`, `EffectsClass`, `AmbientClass`, `VoiceClass` that is set.

Saved volumes apply from the first frame, not only once Settings is opened (`UDAUISubsystem::TryCreate` calls `DAUIAudio::Apply`).

### Sound hooks outside DAAudio

A few gameplay sounds are played directly by the actors that own them, always skipped on a dedicated server:

| Where | Sound | When |
|---|---|---|
| `ADAEnemyCharacter` (`TelegraphSound`) | Attack wind-up | When the enemy starts a telegraphed attack |
| `ADAEnemyCharacter` (`DeathSound`) | Death | When the enemy dies |
| `UDAEnemyDefinition::ParryStaggerSound`, falling back to `FDACombatTuningSettings::ParryStaggerSound` | Parry stagger | When an enemy is staggered by a parry |
| `ADACharacterBase` with `FDACombatTuningSettings::ParryStaggerSound` | Parry stagger | When a character's own attack is parried |

These use `UGameplayStatics::PlaySoundAtLocation` and are not routed through `FDAAudioVolumes`; they follow the Master volume and any sound classes on the assets.

---

## Server authority and replication

None. `DAAudio` is never loaded on a dedicated server (not in `DAServer.Target.cs`) and `ShouldCreateSubsystem` also refuses `NM_DedicatedServer` worlds. It replicates nothing and sends nothing: fights are noticed from what every client already sees (replicated telegraph serials and health), weather from the replicated environment. On a dedicated server with two clients, each hears its own surroundings and the server log has no `LogDAAudio` lines.

---

## Data assets, settings and content

### `Content/DarkAge/Data/Audio.json`

Three lists ([DASoundLibrary.h](https://github.com/Raio-Core/DA/blob/master/Source/DAAudio/Public/DASoundLibrary.h)):

```json
{
  "Ambience": [ { "Id": "...", "Time": "Day", "Weather": "Rain", "Place": "Town",
                  "Seasons": ["Spring", "Summer"], "WeatherHush": 0.7, "Volume": 0.7,
                  "Sounds": ["/Game/Folder/Asset"] } ],
  "OneShots": [ { "Id": "...", "...": "same fields", "IntervalMin": 10, "IntervalMax": 30,
                  "DistanceMin": 800, "DistanceMax": 3000, "Sounds": ["..."] } ],
  "Music":    [ { "Mood": "Explore", "Volume": 1.0, "Tracks": ["..."] } ]
}
```

- `Time`: Any, Day, Night, Twilight. `Weather`: Any, Rain, Snow, Wind, Fog, Lightning. `Place`: Any, Town, Country, Wilds. `Seasons`: Spring, Summer, Autumn, Winter (empty = all year). Leave a condition out for "any".
- JSON defaults: `WeatherHush` 0, `Volume` 1, `IntervalMin` 10, `IntervalMax` 30, `DistanceMin` 0, `DistanceMax` 0 (0 = all around, no direction).
- Paths are written `/Game/Folder/Asset` and turned into `/Game/Folder/Asset.Asset` (`FDASoundLibrary::ToAssetPath`).
- The JSON names sound **waves**, never cues: the packs under `DarkAge/Audio` were copied with an extra `Content` folder, so their cues point at paths that no longer exist.
- `ParseJson` fails with an error naming the entry at fault; `KeepInstalled` drops every sound whose package is not on this machine and any entry left with none. The log then says `LogDAAudio: Audio: N ambience loops, N one-off sounds, N music moods ready; N sounds not installed here.`
- Tracks were matched to moods by name, not by ear; expect to move some about.

The shipped file (counted on master):

| Ambience rule | Time | Weather | Place | Seasons | Hush | Volume | Sounds |
|---|---|---|---|---|---|---|---|
| WoodsByDay | Day | | Country | | 0.7 | 0.7 | 2 |
| FieldsByDay | Day | | Country | Summer, Autumn | 0.8 | 0.4 | 2 |
| Birdsong | Day | | | Spring, Summer | 1.0 | 0.35 | 1 |
| Crickets | Night | | | Summer, Autumn | 1.0 | 0.45 | 1 |
| NightCountry | Night | | Country | | 0.6 | 0.55 | 2 |
| WildsUnease | | | Wilds | | | 0.5 | 2 |
| TownByDay | Day | | Town | | 0.5 | 0.8 | 1 |
| TownByNight | Night | | Town | | 0.4 | 0.7 | 1 |
| Breeze | | | | | | 0.2 | 1 |
| Wind | | Wind | | | | 0.9 | 2 |
| Rain | | Rain | | | | 1.0 | 1 |
| RainOnRoofs | | Rain | Town | | | 0.6 | 1 |
| StormRumble | | Lightning | | | | 0.8 | 2 |

| One-shot rule | Time | Weather | Place | Seasons | Volume | Interval (s) | Distance (cm) | Sounds |
|---|---|---|---|---|---|---|---|---|
| Thunderclap | | Lightning | | | 1.0 | 12 to 45 | all around | 3 |
| Crow | Day | | | | 0.6 | 35 to 120 | 1500 to 5000 | 5 |
| Songbird | Day | | | Spring, Summer, Autumn | 0.5 | 8 to 30 | 800 to 3000 | 13 |
| DawnChorus | Twilight | | | Spring, Summer | 0.55 | 2 to 8 | 800 to 3500 | 9 |
| Grasshopper | Day | | Country | Summer | 0.35 | 6 to 20 | 300 to 1200 | 12 |

| Music mood | Volume | Tracks |
|---|---|---|
| Explore | 1.0 | 4 |
| ExploreNight | 0.85 | 4 |
| Town | 1.0 | 7 |
| TownNight | 0.8 | 2 |
| Wilds | 0.9 | 4 |
| Combat | 1.0 | 9 |
| Boss | 1.1 | 2 |

In all, the file names 93 sound and track entries.

### Sound packs (git-ignored; the repo is public)

The packs are purchased and listed in `.gitignore`: `/Content/DarkAge/Audio/`, `/Content/City_Nature_Sounds/`, `/Content/Thunder_Sounds/`, `/Content/Interface_And_Item_Sounds/`, `/Content/DamageVocalizations_Male/`, `/Content/Audio/_Content/`, `/Content/Medieval_Environment/`, plus `/Content/EasyBuildingSystem/` (tool sounds). Copy them into `Content` on each machine at the same relative path; missing ones are skipped. See [Contributing and Project Rules](Contributing-and-Project-Rules) for why packs never go in git.

### Project Settings > Game > DarkAge UI > Audio

`VolumeMix` and the five sound classes for the settings sliders; see [UI, HUD and Minimap](UI-HUD-and-Minimap).

---

## Saving

Nothing is saved by `DAAudio`. The player's volumes are saved by the UI in `GameUserSettings.ini` (`UDAUIUserPrefs`), and `FDAAudioVolumes` holds them in memory only.

---

## Console and admin commands

| Command | Type | Does |
|---|---|---|
| `da.Audio.Debug 1` | Console variable (`ECVF_Cheat`) | Shows on screen the surroundings (daylight, town, wilds, rain, snow, wind, fog, lightning), the music mood and seconds to the next track, each music voice (loading, fading out, seconds left) and each ambience layer's presence and voice count |
| `da time <hour>` / `da weather <state>` | Admin commands | Change the hour and weather to hear the ambience follow (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)) |
| `da spawn Enemy_...` | Admin command | Spawn an enemy to test fight music |

---

## Tests

Filter `DA.Audio` (7 tests in [DAAudioTests.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAudio/Private/Tests/DAAudioTests.cpp)). No sound device is needed.

| Test | Covers |
|---|---|
| `DA.Audio.Soundscape.Presence` | Presence from time, weather, place, season and hush |
| `DA.Audio.Soundscape.Crossfade` | Equal-power envelope; two crossing voices keep an even loudness |
| `DA.Audio.Music.Mood` | `ChooseMood` and the fallbacks |
| `DA.Audio.Music.Director` | Quiet gaps, settling, night letting a track finish, place change stopping it, fights cutting in |
| `DA.Audio.Music.Fights` | Telegraphs and hurts count, animals' hurts do not, first sight does not, boss death ends boss fights |
| `DA.Audio.Library` | Parses the shipped `Audio.json` |
| `DA.Audio.Volumes` | Clamping and reset of `FDAAudioVolumes` |

### To check in play

1. With `da.Audio.Debug 1`: walk into and out of a settlement; `town` rises and falls and the town loop fades with it.
2. Change the hour and the weather with the admin commands; crickets, birds, rain and thunder come and go smoothly.
3. Let a bandit attack: drums at once, calm again about 12 seconds after the last blow. Shoot a deer: no drums.
4. Two clients on a dedicated server: each hears its own surroundings; the server log has no `LogDAAudio` lines.

---

## Known gaps and open work

- **Packaged builds**: sounds named only in JSON are not cooked on their own. Add the pack folders to "Additional Asset Directories to Cook" before packaging.
- No indoor or cave sound, no rivers or coast. Snow only hushes other sounds; no owned snowfall recording was found.
- Footsteps, creature calls, towns at work, interface sounds and combat impacts are later pieces. The `Interface` volume category exists in `EDAAudioCategory` but no slider sets it.
- The Effects and Voice sliders reach `FDAAudioVolumes`, but no DAAudio sound reads those categories yet; they only act through the sound mix when classes are set.
- Sound hooks on enemies and characters (telegraph, death, parry stagger) bypass `FDAAudioVolumes`.

---

## Related pages

- [Home](Home)
- [UI, HUD and Minimap](UI-HUD-and-Minimap)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [Contributing and Project Rules](Contributing-and-Project-Rules)
- [Architecture and Modules](Architecture-and-Modules)
- [World Time and Weather](World-Time-and-Weather)
- [Living Towns](Living-Towns)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Enemies Bosses and Spawns](Enemies-Bosses-and-Spawns)
- [Combat](Combat)
