# 15. Audio: ambience, music, combat and movement

Module `DAAudio` (`ClientOnly`; in the DA, DAClient and DAEditor targets, not DAServer). It only reads the world and
sends nothing over the network itself. Creatures, towns at work and interface sounds are later pieces.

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

## Combat and movement (unbuilt)

`UDABodySoundSubsystem` plays what bodies do, for the characters near the listener.

| Sound | Where it comes from |
| --- | --- |
| Footsteps, jumps, landings | Movement this client already sees: a step per stride walked, by walking, jogging or running speed. The nearest `MaxWalkers` only; never animals |
| Armour clatter | With every step, landing and roll, by the heaviest armour that shows on a player, the enemy definition's class, or a townsperson's trade (`NpcArmourByRole`: soldiers wear mail). Shields and weapons don't count |
| Player swings, dodge grunts | `UDACombatCueComponent` on the pawn hears its ability system commit an attack or a dodge. The player hears it at once; the server tells the others |
| Enemy swings | The telegraph they already send: the whoosh lands with the blow, and is called off by death or stagger |
| Impacts and cries of pain | `FDACombatHits::ServerApply` reports every blow that lands, with what it hit |
| A blow into a wall or tree, an arrow in the ground | Reported when a swing finds nobody in reach but something solid; each client works out what it is made of |
| Hard breathing | The local player's stamina only. Other players' stamina is not sent to clients, so theirs is not heard |
| Death | Any character seen to die |

Cues are unreliable multicasts from the pawn, so only players who can see it get them, and nothing in the rules reads them.

**What a blow hits.** Mail and plate ring, anything softer is flesh; a guard sounds like the shield, or else the weapon. An
enemy definition can say otherwise (`HitMaterial`): the Husk, the Runner, the Rejoined and the Knot are wood. Animals are
flesh whatever armour class their hide counts as.

**What is underfoot.** First the Surface Type of the physical material, then words in the name of the physical material, mesh
or first material (`SurfaceNames`), then `DefaultGround` for landscape and `DefaultMesh` for anything else. On landscape, rain
turns soft ground to mud and snowfall lays snow. A bought pack whose physical materials use the surface numbers for something
else will sound wrong: change the material, or take that number out of `PhysicalSurfaces`.

**Whose voice.** Players by their character's sex, townspeople by their look, outlaws from `MaleVoices`, the root-touched from
`MonsterVoices`, animals none. Each character keeps the same voice. A voice without a line borrows it from the next.

### Settings (Project Settings > Game > DarkAge Audio)

- **Swings**: volume, lead time, weight per weapon kind, and sounds by weapon item ID, by kind or by weight.
- **Impacts**: volume, heavy scale, sounds per material, parry.
- **Footsteps**: volumes, distance, strides, speeds, and Walk/Jog/Run/Jump/Land sounds per surface. **Surfaces** below it.
- **Armour**: clatter volume, volume and sounds per armour class, and which trades of townspeople wear which class.
- **Breath**: the stamina share it starts below (`BreathThreshold`) and stops above, volume, pause.
- **Voices**: dodge, death and pain switches, which voices there are, sounds per voice.
- **Effects**: everything together: on or off, volume, distance, how many at once, preload.

A slot left empty uses the entry of the same meaning under `Effects` in `Audio.json` (`Swing.Heavy`, `Impact.Metal`,
`Step.Grass.Walk`, `Armour.Mail`, `Voice.MaleB.Hurt`). Enemy definitions have `DeathSounds` of their own.

### Next to the hit effects

The combat feedback in DarkAge Combat has a few impact sounds of its own (a pickaxe clang and a thud). They are off
(`bImpactSounds` under Feedback > Sound), because with both on, metal and blunt blows are heard twice. To use those instead,
switch them on and switch off `bImpactsEnabled` here. Only the ones here know wood, stone and ground apart and follow the
Effects slider.

### Stand-ins

No sword whoosh, clash of metal, or leather and cloth sound was found in the bought packs (searched by file name). Until there
are some: swings are an interface swoosh, higher or lower by weight; metal and parries are a pickaxe pitched up; mail and
plate are steps on metal pitched up; flesh is a body fall and slush pitched down. Leather and cloth are silent.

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
Already in `DA/Content` on the PC: City_Nature_Sounds, EasyBuildingSystem, DarkAge/Audio. To copy (the town
ambience, the fantasy tracks, and the rest listed below):

```powershell
$from = "D:\Work Station\Projects\UE\PreMade"; $to = "D:\Work Station\Projects\UE\DA\Content"
robocopy "$from\Medieval Village Megascans Sample-2e11a225\Content\Audio\_Content\SFX\Amb_Stereo" "$to\Audio\_Content\SFX\Amb_Stereo" /E
robocopy "$from\Medieval Castle (Castle, Medieval Village, Town, Medieval Castle, Medieval Town)-31235bb2\Content\Medieval_Environment\Asset\Sounds" "$to\Medieval_Environment\Asset\Sounds" /E
robocopy "$from\Medieval Village Megascans Sample-2e11a225\Content\Audio\_Content\SFX\Footsteps" "$to\Audio\_Content\SFX\Footsteps" /E
robocopy "$from\Medieval Village Megascans Sample-2e11a225\Content\Audio\_Content\SFX\Foley" "$to\Audio\_Content\SFX\Foley" /E
robocopy "$from\Reaction Quest-59c33f9a\Content\ReactionQuest\Audio\UI" "$to\ReactionQuest\Audio\UI" /E
```

The last three are for combat and movement: grass steps (dry leaves stand in without them), a body fall, and the only swoosh
there is (swings are silent without it).

The packs under `DarkAge/Audio` were copied with an extra `Content` folder, so their sound cues point at paths that no
longer exist. The JSON therefore names the sound waves, never the cues.

## Volume sliders

The Audio section of the settings screen saves the sliders; `DAUIAudio::Apply` passes them to `FDAAudioVolumes::Set`, and
sounds already playing follow at once. Master scales every sound in the game.

## Tests

`DA.Audio.Soundscape.Presence`, `.Crossfade`, `.Dungeon`, `DA.Audio.Music.Mood`, `.Director`, `.Fights`, `.Set`, `DA.Audio.Library` (parses
the shipped JSON), `DA.Audio.Volumes`, `DA.Audio.Body.Swings`, `.Surfaces`, `.BreathAndVoices`, `DA.Gameplay.Combat.Cues.Materials` and `.Hits`. No sound device needed.

## To check in play

1. With `da.Audio.Debug 1`: walk into and out of a settlement; `town` rises and falls and the town loop fades with it.
2. Change the hour and the weather with the admin commands; crickets, birds, rain and thunder come and go smoothly.
3. Let a bandit notice you: drums before its first blow, calm again about 10 seconds after it dies or gives up. Shoot a
   deer: no drums. Walk into a barrow (`DA.Dungeon.Show`): dungeon music after 6 seconds.
4. Two clients on a dedicated server: each hears its own surroundings; the server log has no `LogDAAudio` lines.
5. With `da.Audio.DebugBody 1`, which names each sound as it plays: walk, sprint and jump on grass, a wooden floor and stone;
   then in rain. Steps should match the feet; if not, change the strides.
6. Swing each weapon at air, a bandit, a wall and a Rootrot Husk. The whoosh should peak as the blow lands (`SwingLeadSeconds`).
7. Sprint until out of stamina: breathing starts below a quarter and stops at two fifths.
8. Two clients: each hears the other's swings, rolls, steps and death once, and its own swings once, not twice.

## Gaps

- Packaged builds: sounds named only in JSON are not cooked on their own. Add the pack folders to "Additional Asset
  Directories to Cook" before packaging. Music named in `DA_MusicSet` is cooked with it.
- Fights between players start no fight music, and a fight nearby counts even if it is someone else's.
- No indoor or cave sound, no rivers or coast. Snow only hushes other sounds; no owned snowfall recording was found.
- Combat and movement: see Stand-ins above. Animals have no footsteps, and no death sounds unless their definition names some.
  A soldier in a town clatters like mail but still sounds like flesh when struck.
  Steps follow distance walked, not the animation; anim notifies could replace them later.
