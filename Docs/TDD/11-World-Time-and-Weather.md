# World time, sky and weather, and NPC names

Status: written without a compiler (cloud session). Unbuilt and untested in the editor; see the PR for what to verify.

## One clock

`ADAWorldEnvironment` (module `DASimulation`) is the world's clock. On the server it reads the NPC simulation
(`UDANpcSimulationSubsystem`): `GetSimTimeSeconds()` plus the partial step waiting in `FDASimClock`, so the sky moves
smoothly, and the ratio from `FDASimClock::GetTimeRatio()` each tick, so the runtime 4:1 variable is followed, never copied.
If the simulation is switched off it keeps time itself at `UDASimulationSettings::TimeRatio`.

Every duration in the new code is world time (seconds, hours, days). The ratio is only ever applied by whoever turns real
time into world time. A world day is 86,400 world seconds, which is six real hours at 4:1.

Clients get `{world seconds, ratio}` about every two seconds (`TimeSyncIntervalSeconds`) and carry it forward between updates.
There is no client RPC and no setter a client could call.

## One clock for the sky and the NPCs

Decided Dec 2026: the sun and moon follow the world clock (`SkyDayRealSeconds` = 0, the default in code and in
DefaultGame.ini), the same clock NPC work shifts, the economy, dates and weather run on. NPCs work in daylight and go
home at dark. At the default 4:1 ratio a day is six real hours; to see more dawns per session raise `TimeRatio`
(DarkAge Simulation), which speeds the whole world, not just the sky. `SkyDayRealSeconds` > 0 still gives the sky its
own faster clock (advanced by real seconds), but NPC hours then stop matching the sun.

The NPC simulation reads its hour from the world clock, not its own: the environment pushes `WorldOffsetSeconds`
(world seconds minus simulation seconds, moved by admin skips and restored saves) to
`UDANpcSimulationSubsystem::SetWorldClockOffset`, which adds it to `FDANpcSimContext::CalendarOffsetSeconds`. A jump of
more than one sim step ends any shift work under way (`FDANpcSimulation::EndShiftWork`), so `da time` and `da skip`
send NPCs home or to work at once. Needs and crafts are not fast-forwarded through a skip.

## Saving

The clock is a world section (`DAWorldClock`, `FDAWorldClockPersistence`) in the server's existing checkpoint, registered
with `UDAPersistenceSubsystem::RegisterWorldSection`. It stores world seconds and the sky's day fraction. On load the actor
keeps an offset on top of the simulation's seconds (the simulation restarts at 0 because NPC records are not saved yet) and
rebuilds the weather from the seed. At most one autosave interval of time is lost in a crash.

**Remove when NPC persistence merges** (`feature/npc-market-trading` restores `SimTimeSeconds` itself, so the simulation clock
carries world time and the offset is no longer needed). In `DAWorldEnvironment.cpp` / `.h`: delete `WorldOffsetSeconds`,
`LastRawSeconds`, the "TEMPORARY" jump check in `Tick`, and the offset lines in `RestoreClock` (it then only restores
`ServerSkyDayFraction`). In `DAWorldClockPersistence`: drop `WorldSeconds` from the section (bump `SectionVersion`, read
version 1 and ignore its seconds) and update `DAWorldTimeTests`/`DAWorldClockPersistenceTests`. Keep the section itself:
the sky's day fraction is not in the NPC save. Until then the jump check keeps the clock correct whichever section loads first.

## Sun, moon, calendar

`FDAWorldTime::Compute(Rules, WorldSeconds)` is a pure function returning `FDASkyState`: hour, day, season, sun and moon
direction and elevation, daylight (0..1 with twilight), day phase, moon phase and illumination. Axes: +X north, +Y east,
+Z up, turned by `NorthYawDegrees`. The year starts at the spring equinox; `DaysPerYear` is split into four seasons.
Latitude, axial tilt, start hour and day, and the lunar cycle are in Project Settings > Game > DarkAge World Environment.

## Weather

States: Clear, Overcast, Rain, Storm, Fog, Snow, per region. Each region has a chain of segments (3 to 12 world hours by
default). Segment N is rolled from the weather seed, a CRC of the region name, N and the season at its start, so the same
settings replay the same weather. A segment blends into the next over the last `TransitionHours`. Climates (relative weights
per state) are per region, with season multipliers for rain, storm, fog and snow.

The server replicates only the current and next segment per region. Clients work out the blend from the world time.
A sky setup reads `GetSkyState()` and `GetWeather(Region, Report)`. `Report.Look` holds 0..1 values (cloud cover, rain, snow,
fog, wind, lightning, sunlight) to feed into material or Niagara parameters; nothing names a sky asset. `OnWeatherChanged`
fires on the server and on clients when a region's state changes.

`UDAWorldEnvironmentSubsystem` spawns the actor on the server if the level has none.

## Who sets the sun and the fog

`ADASkyWeatherDriver` (spawned by the world populator) is the only one to set the directional light's strength and colour and
the fog's density. `ADAMoodDirector` (placed in the level) used to set them too, ten times a second to other values. Now it
hands its night and Rootrot looks to the driver (`SetMood`), which lays them over the weather each frame (`FDASkyLight`):

| Value | With a mood on top |
|-------|--------------------|
| Light strength | weather's light x (mood's light / a clear sky's light at that hour) |
| Light colour | weather's colour moved towards the mood's |
| Fog density | weather's fog + (mood's fog - clear-weather fog) |

So the numbers on a mood are what is seen in clear weather under a full moon. Clouds and a thin moon dim it, and rain and
fog thicken it. The mood director still owns the sky light, fog colour, height falloff and start distance, the grade and
the lanterns, and sets everything itself in a level without a weather driver.

Settings: Project Settings > DarkAge Sky, read every frame. `Weather Shows Through Moods` off uses a mood's light and fog as
they are. If moonless nights are too dark, raise `Min Moon Intensity`. `da.Mood.Force 1` holds the night mood for tuning.
Tests: `DA.Sky`.

## What the sky shows

`UDASkyShowComponent` (made by the driver, on clients only) draws the sky from `GetSkyState()` and `GetWeather()`. It decides
nothing: every player in a region sees the same weather, moon, shooting stars and lightning, because each one is worked out
from the shared clock. The sums are in `FDASkyShow`, over plain data, so they are tested without a world.

| Part | How |
|---|---|
| Clouds | Volumetric clouds. `CloudControls` maps cloud cover, storm and wind to the cloud material's own parameters. |
| Stars, Milky Way, moon | `M_DA_NightSky` on a dome round the camera. The stars turn with the hour and the season; the moon shows its real phase. |
| Shooting stars | Two at most at once, with yearly showers that are stronger on moonless nights. |
| Rain and snow | `M_DA_Falling` on three rings round the camera, tilted by the wind. Under a roof only the farthest ring is drawn. |
| Lightning | Lights the sun lamp, the sky and the rain for a moment. |
| Ground | Snow settles and melts, and rain soaks in and dries, over world hours. |

`MPC_DA_Sky` carries the result (`Seasons`, `Snow`, `Wet`, `Night`, `CloudCover`, `Wind`...) to any material that wants it;
the terrain reads it. The night light never shines from below `MinNightLightElevation`, so a moonless night has starlight.

`scripts/editor/make_sky_assets.py` makes the three assets again. Try it in play with `da time 23:30`, `da weather storm`,
`da weather snow` and `da skip 20d`. Rain and snow follow the player's camera, not a free editor camera.

Not done: snow on roofs, rocks and plants; leaves turning in autumn; thunder.

## What weather does to players

Numbers and switches: Project Settings > Game > DarkAge Weather (`UDAWeatherEffectsSettings`). Rules: `FDAWeatherEffects`
(`DALivelihoods/Weather`), plain functions. `UDAWeatherEffectsSubsystem` runs them.

**Exposure.** Once a second the server moves each player's chill and wetness (0..1). The air temperature comes from season,
weather, night and biome; wetness, clothes, fires and hot food change how it feels. Chill creeps towards what the cold calls for
(a minute from none to full) and wears off when warm. A roof within 20 m overhead keeps rain and snow off. Dying clears it. It is
not saved: logging in starts warm and dry.

| Weather | Effect at the defaults |
|---------|------------------------|
| Cold | up to -50% stamina regen (-70% soaked, floor 35%) and -30% max stamina |
| Rain | arrows up to 15% slower and up to 1.5 degrees off the aim; gale 10% and 0.75 degrees more. Scaled by 4600 / `ProjectileSpeed` |
| Snow | up to -25% move speed |
| Fog, rain, snow, wind | shorter enemy notice range, nameplates and NPC glances |
| Heat and frost | food players carry spoils faster or slower (NPC stock does not, to leave the farm-year balance alone) |

The three body effects are one endless effect, `UDAGE_WeatherExposure`, in steps of 5%. Move speed goes through the replicated
`MoveSpeedScale` attribute, which `UDACharacterMovementComponent::GetMaxSpeed` reads on both sides. Arrow drift is rolled on the
server. Bows, enemies, nameplates and glances ask `UDAEnvironmentSensesSubsystem` and know nothing about weather.

**Hot food.** `WarmSeconds` on an item's consumable data makes it hot (roast meat, raised pie and feast platter are). Eating it
removes the chill at once and grants `Status.Weather.HotFood`, 6 degrees warmer, for that long.

**Biomes.** `Lands` are ovals copied from `Data/World/sundered_reach_lands.json` (a test fails if they drift apart); each names a
biome. A `Biomes` entry adds degrees and scales each penalty, or replaces every rule with `bUseOwnRules`. Lands count only in
`LandLevels`; elsewhere `DefaultBiome` applies.

The whole map shares the one weather the sky shows (`WeatherRegion`). When the sky follows the land you stand in,
change `UDAWeatherEffectsSubsystem::GetLook` to match.

**On the HUD.** `UDAWeatherStatusComponent` on the player state carries chill, wetness, near a fire and hot meal to its owner
only, once a second. `UDAUIWeatherWidget` draws it: cold, wet and hot signs beside the stamina bar, a meter that fills with
the cold (Chilly, Cold, Freezing), frost on the screen edges that swells with each breath, and a chat tip the first time.
Everything about it is in Project Settings > DarkAge UI > Weather, read every frame; players can turn the frost off in
Settings > Interface. The hot sign means "warming up" (hot meal or fire): there is no overheating in the rules.
`DA.UI.PreviewChill 0.8` and `DA.UI.PreviewWetness 0.5` show the look without waiting for winter (-1 = off).

Not done: wind chill ignores walls, and most clothes in `Items.json` have no
`Item.Trait.Warm` or `Item.Trait.Waterproof` tag.

## NPC names

`FDANpcNaming` gives every NPC a given name, family name, sex, faction and standing when `FDANpcSimulation::AddNpc` creates it.
Names come from `FDANamingProfile` lists per faction (built in for the five factions, replaceable in the simulation
settings), seeded by `UDASimulationSettings::WorldSeed` and the NPC ID. A child takes a parent's family name through the
parent links (father's, mother's or either, per profile), else a sibling's, else a new one. Marriage renames nobody.
Names are fixed when the NPC is created: linking family afterwards does not rename.

`UDANpcArchetype` gained `FactionId` and `RoleTitle`. `GetNpcTitle` returns "Edda Wainwright, Barrow tanner"
(name, faction word, standing word if any, role).
