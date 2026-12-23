# 15. Audio: ambience and music

Module `DAAudio` (`ClientOnly`; in the DA, DAClient and DAEditor targets, not DAServer). It only reads the world and
sends nothing over the network. Footsteps, creatures, towns at work, interface and combat sounds are later pieces.

## How it works

`UDAAudioSubsystem` (a tickable world subsystem) looks at the world twice a second:

- daylight and season from `ADAWorldEnvironment`; the weather of the region `ADASkyWeatherDriver` shows;
- how much "in town" the listener is, from every `ADASettlement`'s radius plus `TownFadeDistance`;
- whether the zone is full loot (`UDAZoneRiskSubsystem`);
- whether the listener is in a room of an `ADADungeon`;
- fights within `FightRadius`: an enemy hunting a player (`ADAEnemyCharacter::IsEngaged`, one replicated bit), starting an
  attack or losing health. Hunting a deer is not a fight.

**Ambience** loops play as loudly as their conditions are met (`FDASoundscape::Presence`), and cross-fade into their own
next round, so recordings without a clean loop point still work. **One-off sounds** (thunder, crows, songbirds) are tried
at random intervals; half-met conditions mean half as often.

**Music** is run by `FDAMusicDirector`: moods Explore, ExploreNight, Town, TownNight, Wilds, Dungeon, Combat, Boss.
Boss beats combat, combat beats dungeon, dungeon beats town, town beats the wilds and the open country. Calm tracks are
followed by 45 to 120 seconds of quiet. Nightfall lets a track finish; a new place cross-fades to its own music over
`FadeSeconds` (2) once the player has stayed `SettleSeconds` (6). Aggro cross-fades into combat at once (2 s), and combat
crosses back `FightLingerSeconds` (10) after the last threat. A mood with no installed track borrows from the
nearest calm one; fights never do.

Sounds load in the background. A world with no sound device does nothing.

## Data and tuning

- `Content/DarkAge/Data/Audio.json`: which sound plays when. `Time` (Day, Night, Twilight), `Weather` (Rain, Snow, Wind,
  Fog, Lightning), `Place` (Town, Country, Wilds), `Seasons`, `WeatherHush`, `Volume`; one-offs add `IntervalMin/Max` and
  `DistanceMin/Max`. Leave a condition out for "any".
- `DA_MusicSet` (a `UDAMusicSet` data asset, in `Content/DarkAge/Music`): tracks, volume and a silence switch per music
  state. It wins over the Music part of the JSON; a state it leaves out keeps the JSON's tracks. Make it once with
  `scripts/editor/build_music_set.py`, or by hand and name it in the project settings. Changes are heard from the next
  Play In Editor, and so are changes to the JSON.
- Project Settings > Game > DarkAge Audio: the mix, fades, quiet times, fight radius, `bAggroStartsFight`, and `SwitchQuiet`
  for a silence between states instead of a cross-fade.
- `da.Audio.Debug 1` in the console shows the surroundings, the mood and what is playing.

Tracks were matched to moods by name, not by ear. Expect to move some about in the JSON.

## Sound packs (git-ignored; the repo is public)

Missing packs are skipped, and the log line `LogDAAudio: Audio: ... ready; N sounds not installed here` says how many.
Already in `DA/Content` on the PC: City_Nature_Sounds, EasyBuildingSystem, DarkAge/Audio. To copy (19 of the 83 sounds,
including the town ambience and the fantasy tracks):

```powershell
$from = "D:\Work Station\Projects\UE\PreMade"; $to = "D:\Work Station\Projects\UE\DA\Content"
robocopy "$from\Medieval Village Megascans Sample-2e11a225\Content\Audio\_Content\SFX\Amb_Stereo" "$to\Audio\_Content\SFX\Amb_Stereo" /E
robocopy "$from\Medieval Castle (Castle, Medieval Village, Town, Medieval Castle, Medieval Town)-31235bb2\Content\Medieval_Environment\Asset\Sounds" "$to\Medieval_Environment\Asset\Sounds" /E
```

The packs under `DarkAge/Audio` were copied with an extra `Content` folder, so their sound cues point at paths that no
longer exist. The JSON therefore names the sound waves, never the cues.

## Volume sliders

The Audio section of the settings screen saves the sliders; `DAUIAudio::Apply` passes them to `FDAAudioVolumes::Set`, and
sounds already playing follow at once. Master scales every sound in the game.

## Tests

`DA.Audio.Soundscape.Presence`, `.Crossfade`, `.Dungeon`, `DA.Audio.Music.Mood`, `.Director`, `.Fights`, `.Set`, `DA.Audio.Library` (parses
the shipped JSON), `DA.Audio.Volumes`. No sound device needed.

## To check in play

1. With `da.Audio.Debug 1`: walk into and out of a settlement; `town` rises and falls and the town loop fades with it.
2. Change the hour and the weather with the admin commands; crickets, birds, rain and thunder come and go smoothly.
3. Let a bandit notice you: drums before its first blow, calm again about 10 seconds after it dies or gives up. Shoot a
   deer: no drums. Walk into a barrow (`DA.Dungeon.Show`): dungeon music after 6 seconds.
4. Two clients on a dedicated server: each hears its own surroundings; the server log has no `LogDAAudio` lines.

## Gaps

- Packaged builds: sounds named only in JSON are not cooked on their own. Add the pack folders to "Additional Asset
  Directories to Cook" before packaging. Music named in `DA_MusicSet` is cooked with it.
- Fights between players start no fight music, and a fight nearby counts even if it is someone else's.
- No indoor or cave sound, no rivers or coast. Snow only hushes other sounds; no owned snowfall recording was found.
