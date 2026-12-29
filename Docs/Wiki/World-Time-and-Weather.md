# World Time and Weather

DarkAge runs on one world clock. Dates, seasons, the moon, the weather, NPC work shifts, the economy and every in-game duration all read the same world time, which moves at a ratio to real time (4 world seconds per real second by default, the "4:1 ratio" from the design). `ADAWorldEnvironment` in the `DASimulation` module owns that clock on the server, works out the sun, moon and calendar with pure functions (`FDAWorldTime`), rolls seeded weather per region (`FDAWeatherTimeline`), and replicates a small time sync to every client. The sky driver (`ADASkyWeatherDriver`) is the one owner of the sun, moon and fog on each screen and draws a living sky (clouds, rain, snow, lightning, stars, the moon and shooting stars); the mood director (`ADAMoodDirector`) lays its night and Rootrot looks on top. On the server, weather also acts on players: cold, wet, snow and rain change stamina, walking speed, aim and how far people notice each other, and the HUD shows the player's own cold and wet. The HUD clock, audio, farming and shops read the same clock; nothing a client sends can change it.

---

## How it plays

1. A new world starts on the spring equinox (day 0 of the year) at 08:00 on the world clock.
2. Time moves at the running simulation's ratio: 4 world seconds per real second unless an admin or the project settings change it. A world day (86,400 world seconds) is six real hours.
3. The sun rises in the east and sets in the west, climbs higher in summer and stays low in winter (latitude 52 degrees north, axial tilt 23.5 degrees). The moon goes through a 28-world-day cycle and rises later each day.
4. Each region has its own weather: clear, overcast, rain, storm, fog or snow. A spell of weather lasts 3 to 12 world hours (45 minutes to 3 real hours at 4:1) and blends into the next over the last 1.5 world hours.
5. Snow is rare outside winter, storms favour summer and autumn, fog gathers in autumn, and rain turns to snow in winter.
6. NPCs follow the same clock: they work in daylight and go home at dark (see [NPC Simulation](NPC-Simulation)).
7. The HUD shows a line at the top centre of the screen, for example `Day 3  •  Spring  •  Dawn 06:12  •  Rain`.
8. The sky follows the clock and the weather: clouds thicken with the cover and darken in storms, rain and snow fall around the player (and stop overhead under a roof), lightning flashes in storms, and at night the stars and Milky Way turn with the hour and season. The moon shows its real phase, and shooting stars fall, more of them in two yearly showers. A moonless night is starlit, not black.
9. Weather has effects. Cold builds up on a player and cuts stamina regen and maximum stamina; being wet makes it worse. Warm or waterproof clothes, a roof, a hearth, a forge or a heat source help, and a hot meal cures the cold at once and keeps you warm for a while. Snow slows walking, rain and wind slow arrows and push them off the aim, and bad weather shortens how far enemies, NPCs and nameplates can see.
10. Small icons beside the stamina bar show cold, wet and warming, with a meter that reads Chilly, Cold or Freezing, and frost creeps in at the screen edges when you are very cold.
11. When the server restarts, the date and time of day carry on from the last checkpoint, and the weather is rebuilt exactly from the seed.

---

## Rules and numbers

### The clock

| Fact | Value | Source |
|---|---|---|
| World seconds per world day | 86,400 | `FDAWorldTimeRules::SecondsPerDay` (`DAWorldTime.h`) |
| Default time ratio | 4.0 world seconds per real second | `UDASimulationSettings::TimeRatio`, `TimeRatio=4.0` in `Config/DefaultGame.ini` |
| Real time per world day at 4:1 | 6 real hours | 86,400 / 4 |
| Simulation step | 60 world seconds | `StepSimSeconds=60.0` in `Config/DefaultGame.ini` |
| Most simulation steps per frame | 8 | `MaxStepsPerFrame=8` in `Config/DefaultGame.ini` |
| Server to client time sync | every 2.0 real seconds, or at once when the ratio changes | `UDAWorldEnvironmentSettings::TimeSyncIntervalSeconds` |
| Environment actor net update | 2 per second (minimum 1) | `ADAWorldEnvironment` constructor |
| Most weather regions tracked | 128 | `ADAWorldEnvironment::MaxRegions` (a guard, not a design limit) |

The 4:1 ratio is never stored in the world environment's own settings. Whoever turns real time into world time applies it: the NPC simulation clock (`FDASimClock`) when the simulation runs, otherwise the environment actor's fallback clock at `UDASimulationSettings::TimeRatio`. All tuning in `FDAWorldTimeRules` and `FDAWeatherRules` is in world time, so changing the ratio at run time cannot break the calendar or the weather.

### Calendar and sky (`FDAWorldTimeRules`, defaults from `DAWorldTime.h`)

| Setting | Default | Meaning |
|---|---|---|
| `StartHour` | 8.0 | World hour (0-24) when the world clock reads zero |
| `StartDayOfYear` | 0 | Day of the year the clock starts on; 0 is the spring equinox |
| `DaysPerYear` | 96 | Four equal seasons; keep it a multiple of four; clamped to at least 4 |
| `LunarCycleDays` | 28.0 | World days from one new moon to the next; clamped to at least 2 |
| `LatitudeDegrees` | 52.0 | Degrees north; -80 to 80 |
| `AxialTiltDegrees` | 23.5 | How far the sun's path moves between midsummer and midwinter; 0 to 40 |
| `NorthYawDegrees` | 0.0 | Turns north around the up axis; 0 means north is +X and east is +Y |

What the defaults give:

| Quantity | World time | Real time at 4:1 |
|---|---|---|
| One day | 24 world hours | 6 hours |
| One season | 24 world days | 6 days |
| One year | 96 world days | 24 days |
| One lunar cycle | 28 world days | 7 days |

### Formulas

All of these are in `FDAWorldTime::Compute` and its helpers (`DAWorldTime.cpp`).

- Calendar seconds = clamp(world seconds, 0, inf) + `StartHour` x 3600 + `StartDayOfYear` x 86,400. Non-finite or negative input counts as 0.
- `DayNumber` = floor(calendar seconds / 86,400). `DayOfYear` = `DayNumber` mod `DaysPerYear`.
- Season index = floor(`DayOfYear` x 4 / `DaysPerYear`), so with 96 days: Spring days 0-23, Summer 24-47, Autumn 48-71, Winter 72-95.
- Year fraction = (`DayOfYear` + fraction of the day) / `DaysPerYear`.
- Sun declination = `AxialTiltDegrees` x sin(2 pi x year fraction): 0 at the spring equinox, highest at midsummer (day 24), lowest at midwinter (day 72).
- Sun hour angle = (day fraction - 0.5) x 2 pi: 0 at noon, negative in the morning.
- Direction to a body (declination Dec, hour angle H, latitude Lat), in north/east/up:
  - North = sin(Dec) cos(Lat) - cos(Dec) cos(H) sin(Lat)
  - East = -cos(Dec) sin(H)
  - Up = sin(Lat) sin(Dec) + cos(Lat) cos(Dec) cos(H)
  - then turned by `NorthYawDegrees` into Unreal axes (+X north, +Y east, +Z up).
- Moon phase = fraction part of (days elapsed / `LunarCycleDays`): 0 new, 0.25 first quarter, 0.5 full, 0.75 last quarter.
- Moon illumination = (1 - cos(2 pi x phase)) / 2.
- Moon direction uses declination = sun declination x cos(phase angle) and hour angle = sun hour angle - phase angle, so it trails the sun and rises later each day.
- `Daylight` = smoothstep from -6 to +6 degrees of sun elevation (0 at night, 1 in full day).
- `Phase`: `Day` when the sun is at or above +6 degrees, `Night` at or below -6 degrees, otherwise `Dawn` before noon and `Dusk` after.

Worked numbers for the defaults (latitude 52, tilt 23.5, ignoring twilight):

| Day of year | Season | Noon sun elevation | Sun above the horizon |
|---|---|---|---|
| 0 (spring equinox) | Spring | 38.0 degrees | about 12.0 world hours |
| 24 (midsummer) | Summer | 61.5 degrees | about 16.5 world hours |
| 48 (autumn equinox) | Autumn | 38.0 degrees | about 12.0 world hours |
| 72 (midwinter) | Winter | 14.5 degrees | about 7.5 world hours |

### Weather states and their looks

`EDAWeatherState` has six values. Each has a built-in look (`FDAWeatherLook::Default`, `DAWeather.cpp`); every value runs 0..1 so it can feed a material or Niagara parameter directly. `UDAWorldEnvironmentSettings::LookOverrides` can replace any of them.

| State | CloudCover | Rain | Snow | FogDensity | Wind | Lightning | Sunlight |
|---|---|---|---|---|---|---|---|
| Clear | 0.10 | 0.0 | 0.0 | 0.00 | 0.10 | 0.0 | 1.00 |
| Overcast | 0.85 | 0.0 | 0.0 | 0.05 | 0.25 | 0.0 | 0.45 |
| Rain | 0.90 | 0.6 | 0.0 | 0.15 | 0.35 | 0.0 | 0.30 |
| Storm | 1.00 | 1.0 | 0.0 | 0.20 | 0.90 | 0.8 | 0.15 |
| Fog | 0.50 | 0.0 | 0.0 | 0.85 | 0.05 | 0.0 | 0.50 |
| Snow | 0.85 | 0.0 | 0.7 | 0.25 | 0.30 | 0.0 | 0.40 |

A segment's look is the Clear look blended towards the state's look by the segment's intensity, so a weak shower is mostly clear sky.

### Weather sequence (`FDAWeatherRules`, defaults from `DAWeather.h`)

| Setting | Default | Meaning |
|---|---|---|
| `Seed` | 1337 | Same seed and settings give the same weather in every region on every run |
| `MinSegmentHours` | 3.0 | Shortest spell of steady weather, world hours (clamped to at least 0.1) |
| `MaxSegmentHours` | 12.0 | Longest spell, world hours |
| `TransitionHours` | 1.5 | World hours at the end of a segment spent blending into the next; never more than half the segment |
| `MinIntensity` | 0.4 | A segment's strength is picked between this and 1 |
| `RepeatWeightScale` | 0.5 | Weight multiplier for the same state following itself; below 1 keeps weather moving |
| `SnowBySeason` | 0.15 / 0 / 0.25 / 1 | Spring / Summer / Autumn / Winter multiplier on Snow |
| `RainBySeason` | 1 / 1 / 1.2 / 0.4 | Multiplier on Rain |
| `StormBySeason` | 0.8 / 1.4 / 1.2 / 0.4 | Multiplier on Storm |
| `FogBySeason` | 1 / 0.5 / 1.8 / 1 | Multiplier on Fog |

Climate weights (`FDAClimate`, relative weights, not percentages):

| State | Default weight |
|---|---|
| Clear | 5.0 |
| Overcast | 3.0 |
| Rain | 2.5 |
| Storm | 0.6 |
| Fog | 1.0 |
| Snow | 1.0 |

With the default climate and season multipliers, the chance of each state for a new segment (before the repeat penalty) works out to:

| Season | Clear | Overcast | Rain | Storm | Fog | Snow |
|---|---|---|---|---|---|---|
| Spring | 41.2% | 24.7% | 20.6% | 4.0% | 8.2% | 1.2% |
| Summer | 42.2% | 25.3% | 21.1% | 7.1% | 4.2% | 0.0% |
| Autumn | 36.3% | 21.8% | 21.8% | 5.2% | 13.1% | 1.8% |
| Winter | 44.5% | 26.7% | 8.9% | 2.1% | 8.9% | 8.9% |

### How a segment is rolled (`FDAWeatherTimeline::Roll`)

1. The random stream is seeded from `Seed`, the CRC32 of the region name in lower case (FName indices change between runs, so the text is used), the segment index and a fixed salt.
2. The season is the season at the segment's start time.
3. Each state's weight = climate weight x season multiplier (Rain, Storm, Fog, Snow only) x `RepeatWeightScale` if it equals the previous segment's state.
4. Three draws in a fixed order: the state, the length (uniform between min and max segment seconds), the intensity (uniform between `MinIntensity` and 1). The fixed order means a change to one draw never shifts the others between versions.

Segment 0 starts at world second 0. The timeline only moves forward and keeps two segments, `Current` and `Next`; replaying means resetting and advancing to the same time. `AdvanceTo` is capped at 1,000,000 segments per call as a guard against absurd input.

### Blending (`FDAWeatherTimeline::Evaluate`)

- Window = min(transition seconds, half the current segment's duration).
- Alpha = clamp((now - (segment end - window)) / window, 0, 1), then smoothstep (alpha^2 x (3 - 2 alpha)).
- `FDAWeatherReport.State` is the current state, `NextState` the coming one, `TransitionAlpha` the blend, and `Look` the blended values.

---

## How it works

### Classes

| Class or struct | Module, file | Role |
|---|---|---|
| `FDAWorldTimeRules` | `DASimulation`, `Public/World/DAWorldTime.h` | Calendar and sky tuning, all in world time |
| `FDASkyState` | same | One moment: `DayNumber`, `DayOfYear`, `Season`, `Hour` (sky clock), `WorldHour` (world clock), `Phase`, sun and moon direction and elevation, `Daylight`, `MoonPhase`, `MoonIllumination` |
| `FDAWorldTime` | same | Pure functions: `Compute`, `ComputeWithSkyClock`, `SeasonAt`. No world, no actor |
| `EDASeason`, `EDADayPhase` | same | Spring/Summer/Autumn/Winter; Night/Dawn/Day/Dusk |
| `EDAWeatherState`, `FDAWeatherLook`, `FDAWeatherSegment`, `FDASeasonScale`, `FDAClimate`, `FDARegionClimate`, `FDAWeatherRules`, `FDAWeatherReport` | `DASimulation`, `Public/World/DAWeather.h` | Weather data |
| `FDAWeatherTimeline` | same | One region's seeded chain of segments: `Reset`, `AdvanceTo`, `Evaluate`, `ForceCurrent` |
| `ADAWorldEnvironment` | `DASimulation`, `Public/World/DAWorldEnvironment.h` | The world's clock, sun, moon and weather actor (an `AInfo`). One per world, server-owned, always relevant |
| `UDAWorldEnvironmentSubsystem` | same | World subsystem that finds a placed environment or spawns one on the server at begin play |
| `UDAWorldEnvironmentSettings` | `DASimulation`, `Public/World/DAWorldEnvironmentSettings.h` | Project Settings > Game > DarkAge World Environment |
| `FDAWorldClockSave`, `DAWorldClockPersistence` | `DASimulation`, `Public/World/DAWorldClockPersistence.h` | The saved clock section |
| `ADASkyWeatherDriver` | `DA`, `Public/DASkyWeatherDriver.h` | The one owner of the level's directional light and height fog; lays the mood director's look over the weather's; carries the sky show |
| `FDASkyLight`, `FDASkyLightRules`, `FDASkyLook`, `FDASkyMood` | `DA`, `Public/DASkyLight.h` | Pure functions: light and fog from the weather, then a mood laid on top |
| `FDASkyShow`, `FDASkyShowRules`, `FDAMeteorShower` | `DA`, `Public/DASkyShow.h` | Pure functions for stars, moon, shooting stars, lightning, seasons and what the ground wears (snow, wet) |
| `UDASkyShowComponent` | `DA`, `Public/DASkyShowComponent.h` | Draws the sky show on players' machines: night sky dome, volumetric clouds, rings of falling rain and snow |
| `UDASkySettings` | `DA`, `Public/DASkySettings.h` | Project Settings > Game > DarkAge Sky |
| `UDAUnderwaterSubsystem` | `DA`, `Public/DAUnderwaterSubsystem.h` | The underwater view while the player's eye is in water |
| `ADAMoodDirector` | `DA`, `DAMoodDirector.h` | Night and Rootrot screen grade, lanterns; hands its light and fog look to the sky driver |
| `UDAWeatherEffectsSubsystem` | `DALivelihoods`, `Public/Weather/DAWeatherEffectsSubsystem.h` | Server: each player's cold and wet, and the effect that applies them |
| `FDAWeatherEffectRules`, `UDAWeatherEffectsSettings` | `DALivelihoods`, `Public/Weather/DAWeatherEffects.h`, `DAWeatherEffectsSettings.h` | Rules and Project Settings > Game > DarkAge Weather (shared rules, biomes, lands) |
| `UDAGE_WeatherExposure` | `DALivelihoods`, `Public/Weather/DAWeatherExposureEffect.h` | The endless gameplay effect that scales stamina regen, max stamina and move speed |
| `UDAHeatSourceComponent` | `DALivelihoods`, `Public/Weather/DAHeatSourceComponent.h` | "DA Heat Source": warms players near a campfire or brazier |
| `UDAWeatherStatusComponent` | `DALivelihoods`, `Public/Weather/DAWeatherStatusComponent.h` | Sends a player only their own cold, wet and warming state for the HUD |
| `UDAEnvironmentSensesSubsystem`, `FDAEnvironmentSenses` | `DAGameplay`, `Public/Weather/DAEnvironmentSenses.h` | Sight, hearing, aim spread and missile speed in the weather at a spot |
| `UDAUIWeatherWidget`, `DAUIWeatherLogic` | `DAUI`, `Public/DAUIWeatherWidget.h`, `DAUIWeatherLogic.h` | The weather signs, meter and breath frost on the HUD |
| `DAUIHudLogic::FormatWorldClock` | `DAUI`, `Public/DAUIHudLogic.h` | Builds the HUD clock line |

### Data flow

```mermaid
flowchart LR
    Sim["UDANpcSimulationSubsystem<br/>GetSimTimeSeconds + pending step<br/>FDASimClock ratio"] --> Env
    Fallback["Fallback clock<br/>UDASimulationSettings::TimeRatio"] -.no simulation.-> Env
    Env["ADAWorldEnvironment (server)<br/>ServerWorldSeconds = raw + WorldOffsetSeconds"] -->|SetWorldClockOffset| Sim
    Env -->|TimeSync every 2 s| Clients["ADAWorldEnvironment (clients)<br/>carry time forward"]
    Env -->|Regions: current + next segment| Clients
    Env --> Save["DAWorldClock world section"]
    Clients --> Driver["ADASkyWeatherDriver"]
    Clients --> Mood["ADAMoodDirector"]
    Clients --> HUD["HUD clock"]
    Clients --> Audio["UDAAudioSubsystem"]
```

### Server tick (`ADAWorldEnvironment::Tick`)

1. `ReadServerTime` gets raw world seconds and the ratio. If the NPC simulation is running it uses `GetSimTimeSeconds()` plus `GetClock().GetPendingSimSeconds()` (the partial step waiting, so the sky moves smoothly rather than once per 60-second sim step) and `GetClock().GetTimeRatio()`. Otherwise it advances its own fallback clock by real delta x ratio, where the ratio is an admin override if one was set, else `UDASimulationSettings::TimeRatio`.
2. A temporary jump check: if raw time leaps forward by more than 3,600 world seconds plus two frames' worth, the simulation's own clock was restored from a save, so `WorldOffsetSeconds` is re-anchored to keep world time continuous.
3. `ServerWorldSeconds` = max(previous, raw + `WorldOffsetSeconds`). The clock never runs backwards, even after a hitch.
4. `SyncNpcClock` pushes `WorldOffsetSeconds` to `UDANpcSimulationSubsystem::SetWorldClockOffset` when it differs by more than 0.5 seconds, so NPC hours follow the sun.
5. The sky's day fraction: with `SkyDayRealSeconds` = 0 it is the world hour / 24; above 0 it advances by real delta / `SkyDayRealSeconds` on its own.
6. If the ratio changed or `TimeSyncIntervalSeconds` passed, `PublishTimeSync` fills the replicated `TimeSync`.
7. Each region's timeline is advanced to `ServerWorldSeconds`. When at least one segment passed, the replicated entry is updated; if the state changed, `OnWeatherChanged` fires on the server. Any change forces a net update.

### Clients

- `OnRep_TimeSync` stores the server's world seconds, sky fraction and the local real time.
- `GetWorldSeconds` on a client = last reported world seconds + (real seconds since then x replicated ratio).
- `GetSkyDayFraction` on a client is computed from world time when the sky follows the world clock, or carried forward on its own real-time pace when `SkyDayRealSeconds` > 0.
- `OnRep_Regions` compares each region's current state with the last seen one and fires `OnWeatherChanged` on the client when it changed.
- `GetWeather(Region, Report)` returns false on a client until the server has told it about that region (the report is clear sky). On the server, asking for an unknown region starts it.

### One clock for sky and NPCs (and the optional separate sky clock)

The default (decided December 2026, `SkyDayRealSeconds=0.0` in `DefaultGame.ini`) is one clock: the sun and moon follow world time, the same time NPC shifts, the economy, dates and weather run on. To see more dawns per play session, raise `TimeRatio` under DarkAge Simulation, which speeds the whole world.

If `SkyDayRealSeconds` is set above 0, the sky gets its own faster clock (real seconds per sky day). Then `FDASkyState.Hour` is the sky's hour and `FDASkyState.WorldHour` is the economy's hour; anything that must agree with NPCs or the economy should read `WorldHour`. `FDAWorldTime::ComputeWithSkyClock` keeps the day number, season, year position and moon phase on world time however fast the sky turns.

### NPC hours and time skips

The environment adds `WorldOffsetSeconds` (world seconds minus simulation seconds, moved by admin skips and restored saves) to `FDANpcSimContext::CalendarOffsetSeconds` through `UDANpcSimulationSubsystem::SetWorldClockOffset`. A jump of more than one sim step ends any shift work under way (`FDANpcSimulation::EndShiftWork`), so `da time` and `da skip` send NPCs home or to work at once. Needs and crafts are not fast-forwarded through a skip; running the simulation through skipped time would stall the server. The daily town count and shop opening hours also read the world clock offset (`UDATownSubsystem`, `UDAShopSubsystem`).

### Who else reads the clock

| Reader | What it uses |
|---|---|
| `UDAFarmSubsystem::GetSeason` | Season from the environment; `UDAFarmSettings::SeasonWithoutEnvironment` when there is none |
| `UDAShopSubsystem` | `FDAWorldTime::Compute(...).WorldHour` for opening hours |
| `UDATownSubsystem` | Daily count hour, on calendar seconds plus the world clock offset |
| `UDAStructureSubsystem` | World seconds for building progress and state changes |
| `UDAAudioSubsystem::GatherSurroundings` | `Daylight`, `Season`, and the weather look's rain, snow, wind, fog and lightning, from the sky driver's region (or the first region) |
| `DAUIHud` | The top-centre clock line |
| Admin overlays and build tools | Sky hour and weather for display |

### Sky and weather driver (`ADASkyWeatherDriver`)

Spawned by the world populator in `Lvl_SunderedReach` (region `SunderedReach`) and `Lvl_Hollow` (region `Lvl_Hollow`); see [World Map and Terrain](World-Map-and-Terrain). It replicates and is always relevant, but does nothing on a dedicated server. It is the only thing that sets the sun's light and the fog while it is in the level. Every tick on a machine with a screen it:

- finds the first `ADirectionalLight` and first `AExponentialHeightFog` in the level (and makes the light movable);
- works out the weather's look (`FDASkyLight::FromWeather`): sunlight from `SunIntensity` x daylight x the weather's sunlight (never below `MinSunIntensity` by day); by night the moon's light from `MoonIntensity` x illumination, never below `MinMoonIntensity`; colours day, dawn and dusk, or moon; fog `ClearFogDensity` + weather fog x `WeatherFogDensity`;
- lays the mood director's current mood on top (`FDASkyLight::ApplyMood`): light is scaled, colour tinted and fog added. With `bWeatherShowsThroughMoods` on, a mood's numbers are its look in clear weather under a full moon, so clouds and a thin moon dim it and rain and fog thicken it;
- points the light at the sun by day, or at the moon once daylight is at or below `MoonBelowDaylight`; the night light never shines from lower than `MinNightLightElevation`, so on a moonless night it stands in for starlight from above;
- turns the light only in small steps (`Sun.StepDegrees` in the performance settings), because every turn redraws all its shadows;
- runs the sky show (below) and adds a lightning flash to the light (`LightningIntensity`, tinted blue-white).

| Property | Default |
|---|---|
| `WeatherRegion` | `SunderedReach` |

The old `MaxSunIntensity` and `BaseFogDensity` properties are gone; their numbers are now `SunIntensity` and `ClearFogDensity` under DarkAge Sky.

### The living sky (`UDASkyShowComponent`, `FDASkyShow`)

The sky driver carries a `UDASkyShowComponent` and calls it every frame. It is made on players' machines only. Everything is worked out from the shared clock and the region's weather, so everyone in a region sees the same sky and nothing new is sent over the network.

- **Clouds:** an engine volumetric cloud layer (`CloudMaterial`, from `CloudBottomKm` 2.2 km up, `CloudHeightKm` 5 km thick). `CloudControls` map cloud material numbers to cover, storm, wind or the lightning flash.
- **Rain and snow:** rings of falling streaks or flakes (`M_DA_Falling`) around the eye, following the weather and the wind. Under a roof (a trace 30 m straight up, checked four times a second) only the outer ring shows.
- **Lightning:** flashes at up to `FlashesPerMinute` (7) when a storm is at its worst, scaled by `LightningStrength`.
- **Night sky:** a dome (`M_DA_NightSky`) with the atmosphere, stars and the Milky Way turned by the hour, the season and the latitude, and the moon at its real phase.
- **Shooting stars:** `MeteorsPerMinute` (0.5) on a common clear night, each burning `MeteorSeconds` (0.8 s). Two built-in showers build and fade over a night either side of their peak: day 38 (late summer, 30 times as many) and day 74 (midwinter, 20 times).
- **Ground values:** snow lies after `SnowSettleHours` (3 world hours) of the heaviest snowfall and melts over `SnowMeltHours` (14, slower in winter, faster in summer); ground soaks in `SoakHours` (0.4) of heavy rain and dries in `DryHours` (4). These, the season shares, wind and the star and moon directions go into the material parameter collection `MPC_DA_Sky`, which the ground material of the Sundered Reach reads.
- Any missing material is left out and the rest still works. The materials and `MPC_DA_Sky` are made by `scripts/editor/make_sky_assets.py` in `/Game/DarkAge/World/Sky`.

### Underwater (`UDAUnderwaterSubsystem`)

On players' machines only. While the local player's eye is in a water volume, the view closes in to a murk: green in rivers and lakes, bright blue in the sea by day, near black at night. The material (`UnderwaterMaterial`, default `/Game/DarkAge/World/M_SR_Underwater`) is made by `scripts/editor/water_material.py`; without it nothing changes.

### Mood director (`ADAMoodDirector`)

Placed in `Lvl_SunderedReach` by the `mood` stage of `scripts/editor/dress_world.py` (label `SR_dress_mood`, one Rootrot area centred at (60000, 20000) cm with radius 45000 cm, about 1 km north-east of the map centre, over the Ashen Waste). It is cosmetic only: each client works it out from the replicated clock and nothing is sent. Ticks every 0.1 seconds, disabled on a dedicated server.

- At begin play it reads the level's own daytime values (sun intensity, colour and rotation, sky light intensity, fog density, falloff, colour and start distance) as the `Day` mood, and turns on real-time capture for the sky light so the ground does not go black at night.
- Night blend = 1 - `Daylight`. Rootrot blend = 1 inside an area's `Radius`, fading to 0 over `FadeMetres` beyond it, measured from the first player's view point.
- It lerps light, sky light, fog and a post-process grade (exposure bias, contrast, saturation, white temperature) from `Day` towards `Night`, then towards `Rootrot`.
- While the sun is more than slightly above the horizon (direction Z > 0.1) the directional light follows the clock's sun; below that the same light stands in as the moon at `MoonRotation`.
- When the level has an `ADASkyWeatherDriver`, the director does not set the directional light's strength and colour or the fog density itself: it hands its blended look to the driver (`SetMood`), and the driver lays it over the weather. Without a driver it sets everything itself, as before. Crossing into the Rootrot fades the colour grade, fog height and fog start in with the rest instead of snapping.
- Lights on actors tagged `DA.Lantern` are lit at `LanternIntensity` x max(night, Rootrot) and hidden below 0.05. `dress_world.py` places point lights with this tag on a ring around each settlement (2 per hamlet, 4 per village, 8 per town, 14 per city, 6 per hold).

| Property | Default |
|---|---|
| `Night` (`FDAMood`) | `LightIntensity` 2.5, `LightColor` (0.33, 0.44, 0.46), `SkyLightIntensity` 2.5, `FogDensity` 0.04, `FogHeightFalloff` 0.2, `FogColor` (0.12, 0.15, 0.22), `FogStartMetres` 8, `ExposureBias` 2.2, `Contrast` 1.08, `Saturation` 0.92, `WhiteTemperature` 6886 |
| `Rootrot` (`FDAMood`) | as Night but `LightColor` (0.45, 0.40, 0.25), `FogDensity` 0.12, `FogColor` (0.09, 0.08, 0.04), `Saturation` 0.65 |
| `RootrotAreas` (`FDAMoodArea`) | default area: `Radius` 30000 cm, `FadeMetres` 80 |
| `LanternTag` | `DA.Lantern` |
| `LanternIntensity` | 2500 |
| `MoonRotation` | pitch -24, yaw 113 |

The console variable `da.Mood.Force` (default -1) holds the night blend at a value from 0 to 1 for tuning; -1 follows the clock.

### HUD clock

`UDAUIHud` adds a 15-point bold text in the accent colour at the top centre (16 px down). Each tick it reads `GetSkyState()` and the weather of the first weather region (`GetWeatherRegions()[0]`), and shows `DAUIHudLogic::FormatWorldClock`:

`Day <n>  •  <Season>  •  <Phase> <hh>:<mm>  •  <Weather>`

The day shown is at least 1. The hour is the sky clock's `Hour`.

### What weather does to players (`UDAWeatherEffectsSubsystem`)

Everything here is decided on the server, checked every `CheckSeconds` (1 real second) per player. The whole map shares the one weather the sky shows (`WeatherRegion`, default `SunderedReach`); only its effects change with the biome a player stands in.

1. **Air temperature:** the season's temperature (spring 12, summer 22, autumn 9, winter -2 degrees C), plus rain (-3 at full rain), snow (-4), wind (-3 in a full gale) and darkness (-5 at full night), plus the biome's own offset.
2. **Feels like:** air temperature, plus worn clothing warmth (up to `MaxClothingWarmthC`, 14), plus nearby heat (a hearth gives 12 within 6 m, a forge 10 within 5 m, a `UDAHeatSourceComponent` 12 within 5 m by default), plus 6 while a hot meal is in you, minus up to 8 for being soaked.
3. **Chill** (0 to 1) creeps towards what the cold calls for when the feel is below `ComfortC` (5 C), reaching 1 at 20 degrees below it. It rises at 1/60 per second and falls at 1/30 per second, three times faster by a fire.
4. **Wetness** (0 to 1) rises in rain or snow (snow wets 0.4 as much) unless a roof is within 20 m overhead; waterproof gear keeps some off (two 0.5 cloaks keep off 0.75). It dries at 1/240 per second at 10 C, faster in warm air and much faster by a fire.
5. **Effects**, through one endless effect (`UDAGE_WeatherExposure`): stamina regen loses up to 50 % at full chill and 20 % more when soaked (never below 35 %); maximum stamina loses up to 30 % at full chill (never below 50 %). Snow above 0.1 slows walking by up to 25 % (never below 60 %), through the replicated attribute `MoveSpeedScale`, so client prediction uses the server's number.
6. **Senses and missiles** (`FDAEnvironmentSenses`): fog takes up to 65 % of sight, snow 30 %, rain 15 % (never below 30 %); rain takes up to 40 % of hearing and a gale 30 % (never below 40 %). Noticing is 70 % sight. Enemy notice range, NPC glances and nameplates use it. Player missiles lose up to 15 % speed in heavy rain and 10 % in a gale (never below 60 %), and stray up to 1.5 degrees in the heaviest rain and 0.75 in a gale, more for slower missiles than the starter bow (`SpreadReferenceSpeed` 4600).
7. **Food on players:** carried food spoils twice as fast every 10 degrees above 12 C and half as fast below (0.25 to 2.5 times), and barely ages at or below freezing. Salted, smoked and dried food (`Item.Trait.Preserved`) is not sped up by heat.
8. **Hot food:** cooked meat and roast fish keep you warm for 300 seconds, raised pie for 480, a feast platter for 900. Eating one drives out all chill at once (`HotFoodChillCure` 1) and grants `Status.Weather.HotFood`.
9. Dying clears chill and wetness: the next life starts warm and dry.

Clothing that warms or keeps rain off by default: anything tagged `Item.Trait.Warm` (+6) or `Item.Trait.Waterproof` (0.6), and by item ID the robe (+5), leather jerkin (+2, 0.2), fur-lined felt coat (+9, 0.1), quilted wool padded coat (+6), the grey and madder red wool cloaks (+5, 0.2) and the beeswaxed wool cloak (+5, 0.6).

Biomes (`Biomes`, degrees C offset, then wetting, aim, snow slowing and senses multipliers where they differ from 1):

| Biome | Temperature | Other changes |
|---|---|---|
| `heartland` | 0 | |
| `downs` | 0 | aim 1.1 |
| `moor` | -2 | wetting 1.1, aim 1.2, snow 1.1 |
| `mountain` | -7 | aim 1.3, snow 1.4 |
| `steppe` | -1 | aim 1.3 |
| `coast` | +1 | wetting 1.2, aim 1.3, snow 0.7 |
| `marsh` | 0 | wetting 1.4, snow 1.2, senses 1.2 |
| `rootwood` | +1 | wetting 0.7, aim 0.7, snow 0.8, senses 1.2 |
| `redwaste` | +5 | wetting 0.8, snow 0.5 |
| `rootrot` | 0 | wetting 1.2, senses 1.3 |

A biome entry can also replace all the rules (`bUseOwnRules`). `Lands` holds the thirteen lands of `Data/World/sundered_reach_lands.json` as ellipses in world centimetres, small ones first, used only in the levels listed in `LandLevels` (`Lvl_SunderedReach`). Outside every land the biome is `DefaultBiome` (`heartland`).

### Weather signs on the HUD (`UDAUIWeatherWidget`)

The server sends each player only their own state through `UDAWeatherStatusComponent`, which is created on the player state the first time there is something to show. The widget draws, beside the stamina bar:

- **Icons:** a snowflake when cold, a drop when wet (from 0.12 wetness), a flame while a hot meal or a fire is warming you (by default only when you are also cold or wet).
- **Exposure meter:** fills with chill and reads Chilly (from 0.05), Cold (0.4) or Freezing (0.75).
- **Breath frost** on the screen edges from 0.35 chill, swelling with each breath. Players can turn it off in Settings > Interface.
- **Chat tips** the first time a player gets cold and the first time they get wet (by default once per computer).

The built-in icons and frost are drawn in code, so no art is needed. The console variables `DA.UI.PreviewChill <0..1>` and `DA.UI.PreviewWetness <0..1>` preview the signs; -1 turns each preview off.

---

## Server authority and replication

| Item | Where it runs | Replication |
|---|---|---|
| World seconds, ratio, sky fraction | Server only, in `Tick` | `TimeSync` (`FDAWorldTimeSync`: `WorldSeconds`, `TimeRatio`, `SkyDayFraction`, `SkyDayRealSeconds`), `ReplicatedUsing = OnRep_TimeSync`, to everyone |
| Weather timelines | Server only (`TMap<FName, FDAWeatherTimeline>`) | `Regions` (`TArray<FDARegionWeather>`: `Region`, `Current`, `Next`), `ReplicatedUsing = OnRep_Regions`, to everyone |
| Blend and look | Computed on each machine from the replicated pair and its own world time | Not sent |
| Admin changes (`AdminSetSkyHour`, `AdminAdvanceWorldTime`, `AdminSetTimeRatio`, `AdminForceWeather`) | Server only; each returns false and changes nothing on a client | Through the same replicated properties |
| Sky driver, sky show, mood director, underwater view, HUD clock, audio | Every machine with a screen | Nothing sent |
| Chill, wetness and their effect | Server only (`UDAWeatherEffectsSubsystem`) | The gameplay effect's attributes replicate as usual; `MoveSpeedScale` replicates so movement prediction matches |
| A player's own weather signs | Server fills `UDAWeatherStatusComponent` on the player state | Sent to that player only |

There is no client RPC and no setter a client can call. `RegisterRegion` does nothing on a client.

---

## Data assets, settings and content

### Project Settings > Game > DarkAge World Environment (`UDAWorldEnvironmentSettings`)

| Property | Default | Notes |
|---|---|---|
| `bEnabled` | true | Turns the sky clock and weather off without removing anything (the subsystem then spawns no environment) |
| `Time` (`FDAWorldTimeRules`) | see the calendar table | |
| `Weather` (`FDAWeatherRules`) | see the weather table | |
| `DefaultClimate` (`FDAClimate`) | see the climate table | Used for any region without an entry |
| `RegionClimates` (`TArray<FDARegionClimate>`) | empty | Per-region climates by region name (the same names markets and NPC homes use). Regions listed here start automatically at begin play |
| `LookOverrides` (`TMap<EDAWeatherState, FDAWeatherLook>`) | empty | Replaces the built-in look for a state |
| `SkyDayRealSeconds` | 0.0 | 0 = sky follows the world clock; above 0 = real seconds per sky day on a separate clock |
| `TimeSyncIntervalSeconds` | 2.0 | Minimum 0.5 |

`Config/DefaultGame.ini` sets `bEnabled=True`, `TimeSyncIntervalSeconds=2.0` and `SkyDayRealSeconds=0.0` under `[/Script/DASimulation.DAWorldEnvironmentSettings]`, and `TimeRatio=4.0` under `[/Script/DASimulation.DASimulationSettings]`.

### Project Settings > Game > DarkAge Sky (`UDASkySettings`)

Read every frame, so changes show while playing in the editor.

| Property | Default | Notes |
|---|---|---|
| `SunIntensity` | 10.0 | Midday sun under a clear sky |
| `MinSunIntensity` | 0.2 | The sun is never weaker by day |
| `DayColor`, `DawnAndDuskColor` | (1.0, 0.96, 0.9), (1.0, 0.68, 0.42) | |
| `MoonIntensity` | 1.4 | Full moon under a clear sky |
| `MinMoonIntensity` | 0.35 | Raise it if dark nights are unplayable |
| `MinNightLightElevation` | 35 degrees | Stands for starlight on a moonless night |
| `MoonColor` | (0.45, 0.58, 0.85) | |
| `MoonBelowDaylight` | 0.05 | The light stands in for the moon below this daylight |
| `LightningIntensity` | 5.0 | Added at the height of a flash |
| `ClearFogDensity` | 0.015 | |
| `WeatherFogDensity` | 0.035 | Added in the thickest weather fog |
| `bWeatherShowsThroughMoods` | true | |
| `Show` (`FDASkyShowRules`) | see The living sky | Meteors, showers, lightning, snow and wet ground |
| `bNightSky`, `bClouds`, `bFallingRainAndSnow` | true | Switch each part of the sky show |
| `CloudQuality` | 0.6 | |
| `LightningStrength` | 1.0 | |
| `CloudBottomKm`, `CloudHeightKm` | 2.2, 5.0 | |
| `CloudMaterial`, `NightSkyMaterial`, `FallingMaterial`, `UnderwaterMaterial`, `SharedValues` | engine simple volumetric cloud; `/Game/DarkAge/World/Sky/M_DA_NightSky`, `M_DA_Falling`; `/Game/DarkAge/World/M_SR_Underwater`; `/Game/DarkAge/World/Sky/MPC_DA_Sky` | |

### Project Settings > Game > DarkAge Weather (`UDAWeatherEffectsSettings`)

| Property | Default | Notes |
|---|---|---|
| `bEnabled` | true | Off = weather is only something to look at |
| `CheckSeconds` | 1.0 | Real seconds between exposure checks |
| `WeatherRegion` | `SunderedReach` | The region everyone is in; a level without it uses its first region |
| `Rules` (`FDAWeatherEffectRules`) | see What weather does to players | `Temperature`, `Exposure`, `Spoilage`, `Senses`, `Snow` |
| `Biomes`, `Lands`, `LandLevels`, `DefaultBiome` | see the biome table | |

### Project Settings > DarkAge UI > Weather (`FDAUIWeatherSettings`)

Icon and meter positions, sizes and colours, the thresholds above, your own icon or frost art, frost strength, reach and breathing, tip text and how often tips show (`Never`, `FirstTimeOnly`, `EveryLogin`). Read every frame.

### Regions that get weather

- Every entry in `RegionClimates` (none are configured today).
- `Lvl_SunderedReach`: the world populator registers `SunderedReach` and then every site ID from `Data/World/sundered_reach_sites.json` (75 sites), all on the default climate.
- `Lvl_Hollow`: `Lvl_Hollow`.
- Any region a server-side caller asks for with `GetWeather` or `RegisterRegion`.

`Data/World/sundered_reach_lands.json` lists thirteen named lands with a `climate` field. Its `climate` is not read for rolling weather; the same lands, copied by hand into `UDAWeatherEffectsSettings::Lands`, only decide which biome's weather effects apply.

### Spawning the environment

`UDAWorldEnvironmentSubsystem::OnWorldBeginPlay` (server and listen server only, and only when `bEnabled`): if the level already holds an `ADAWorldEnvironment` it is used; otherwise one is spawned at the origin. A second environment is ignored with a warning.

---

## Saving

| Section | Kind | Version | Contents |
|---|---|---|---|
| `DAWorldClock` | World section, registered with `UDAPersistenceSubsystem::RegisterWorldSection` | 1 (`DAWorldClockPersistence::SectionVersion`) | Two 64-bit values: world seconds and the sky day fraction (`FDAWorldClockSave`) |

- `Write` is deterministic: the same values always give the same bytes.
- `Read` refuses an unknown version, too few or too many bytes, negative or non-finite seconds, and a sky fraction outside [0, 1). On failure nothing is applied.
- The section is registered even if saving is off, so a server that turns saving on later finds nothing missing.
- On load, `RestoreClock` sets `WorldOffsetSeconds` = saved seconds - current raw seconds (the simulation restarts at 0 because its own clock was not saved when this was written), restores the sky fraction (or recomputes it from world time when the sky follows the world clock), pushes the offset to the NPC simulation, rebuilds every region's weather from the seed, and publishes a time sync.
- Weather needs nothing of its own: it is a pure function of the seed and world seconds.
- At most one autosave interval of time is lost in a crash.

`Docs/TDD/11-World-Time-and-Weather.md` describes the offset as temporary: once NPC persistence restores `SimTimeSeconds` itself, `WorldOffsetSeconds`, `LastRawSeconds`, the jump check and the offset lines in `RestoreClock` are to be removed and `WorldSeconds` dropped from the section (with a version bump). The code on master still carries the offset and the jump check; see [Server Persistence](Server-Persistence) for what the NPC save covers.

---

## Console and admin commands

All are `da` commands typed in the `~` console (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)).

| Command | Aliases | Arguments | Minimum role | What it does |
|---|---|---|---|---|
| `da clock` | `date` | none | Moderator | Prints the day, day of year, season, sky hour and phase, world clock hour, and time speed |
| `da time` | `settime` | `<hour \| hh:mm>` | Developer | With no argument, prints the clock. Otherwise moves the clock forward to that time of day (18, 6.5, 21:30). With the sky on the world clock, world time skips forward to the next time it is that hour (never backwards), so NPCs follow; with a separate sky clock only the sky moves |
| `da weather` | `wx` | `[state] [intensity 0-1] [length] [region]` | Developer | With no argument, lists each region's state and any transition in progress. Otherwise sets `clear`, `overcast`, `rain`, `storm`, `fog` or `snow`; the other words may come in any order: a number 0-1 is intensity (default 1), a word with a unit is a length (default `UDAAdminSettings::DefaultWeatherHours`, 6 world hours), `all` or nothing means every region, anything else is matched against region names. After the forced spell the seeded sequence carries on |
| `da sim` | `npcs` | none | Moderator | NPC simulation status, simulated time, time speed and step |
| `da skip` | `advance` | `<length>` (30m, 6h, 2d, "1d 6h"; a plain number is hours) | Developer, development builds only (`DA_WITH_DEV_CHEATS`) | Skips world time forward: date, season, moon and weather jump; NPCs are not fast-forwarded but shifts end at once |
| `da timescale` | `timespeed` | `<ratio \| pause \| reset>` | Developer, development builds only | World seconds per real second for everything (sky, date, NPCs, spoilage). 0 or `pause` stops the world; `reset` goes back to `UDASimulationSettings::TimeRatio`. Capped at `UDAAdminSettings::MaxTimeRatio` (3600) |
| `da.Mood.Force <0..1>` | | console variable | | Holds the mood director's night blend; -1 follows the clock |

`AdminForceWeather` replaces the current segment from now for the given duration (at least `MinSegmentHours`), with no blend in, then rolls a fresh `Next` after it. `AdminSetTimeRatio` sets the simulation clock's ratio when it runs and also records a fallback override, so the ratio holds if the simulation stops later.

---

## Tests

Run with the filter `DA.` (with the dot). Relevant prefixes:

| Test | Covers |
|---|---|
| `DA.Simulation.World.Calendar.ClockIsWorldTimeAndBadInputIsSafe` | World seconds map to the calendar; bad input counts as 0 |
| `DA.Simulation.World.Calendar.SeasonsAndTilt` | Season boundaries and the sun's yearly swing |
| `DA.Simulation.World.Calendar.SkyClockSplitsTimeOfDayFromTheDate` | `ComputeWithSkyClock` keeps the date on world time |
| `DA.Simulation.World.Sun.NoonAndMidnight` | Sun highest at noon, lowest at midnight |
| `DA.Simulation.World.Sun.RisesEastSetsWest` | Direction of sunrise and sunset |
| `DA.Simulation.World.Moon.PhaseAndPosition` | Moon phase, illumination and position |
| `DA.Simulation.World.Weather.SameSeedReplaysExactly` | Determinism |
| `DA.Simulation.World.Weather.SeedAndRegionChangeTheSequence` | Seed and region both change the chain |
| `DA.Simulation.World.Weather.SegmentsAreContiguousAndInRange` | No gaps, lengths within limits |
| `DA.Simulation.World.Weather.TransitionsBlendSmoothly` | Blend alpha and look |
| `DA.Simulation.World.Weather.ClimateAndSeasonShapeTheRoll` | Climate weights and season multipliers |
| `DA.Simulation.World.Weather.ForcedWeatherHoldsThenCarriesOn` | `ForceCurrent` |
| `DA.Simulation.World.Persistence.RoundTripIsExact` | `DAWorldClock` section round trip |
| `DA.Simulation.World.Persistence.BadSectionsAreRefusedAndChangeNothing` | Damaged sections |
| `DA.Simulation.Clock.FourToOneRatio`, `DA.Simulation.Clock.CapsStepsAfterHitch` | The simulation clock the environment reads |
| `DA.Simulation.Work.ShiftFollowsTheWorldClock` | NPC shifts follow the world clock offset |
| `DA.UI.Hud.WorldClockFormat` | The HUD clock line |
| `DA.Sky.LightFromAbove`, `DA.Sky.Weather`, `DA.Sky.MoodOverWeather`, `DA.Sky.MoodLayers` | Light and fog from the weather, and moods laid on top |
| `DA.Sky.Stars`, `DA.Sky.Meteors`, `DA.Sky.Lightning`, `DA.Sky.Seasons`, `DA.Sky.Ground` | The sky show's sums |
| `DA.Sky.Underwater.SeaIsBlue` | Sea against lake water for the underwater view |
| `DA.Livelihoods.WeatherEffects.*` | `ColdBuildsUpAndWearsOff`, `EffectChangesAttributes`, `SnowSlowsAndRainSpoilsAim`, `HeatSpoilsAndFrostKeeps`, `BiomesChangeTheRules`, `LandsMatchTheMap`, `StatusForTheHud` |
| `DA.Gameplay.Consumables.HotFoodWarms` | Hot food cures cold and keeps you warm |
| `DA.UI.Weather.Signs`, `DA.UI.Weather.ColdLevels`, `DA.UI.Weather.Frost` | The HUD signs |

Status of individual features: see `CHANGELOG.md` (the world clock entry was written before a local compile; master has since been compiled and the `DA.` tests run by the owner).

---

## Known gaps and open work

- `RegionClimates` is empty, so every region rolls weather on the default climate. The whole map shares the one weather the sky shows (`SunderedReach`); only its effects change by biome.
- The sky driver, the HUD clock and the weather effects each read one region (the driver's `WeatherRegion`, the HUD's first registered region, the effects' `WeatherRegion`), not the weather where the player stands.
- Weather effect numbers, including the biome ones, are first guesses. Not yet tried in a running game: snow slowing two players without rubber-banding, and hot food bringing max stamina back.
- Chill and wetness are not saved: logging out and in clears them.
- Enemy arrows are not slowed or pushed by weather; they do not use the player projectile path.
- NPC stock spoils as before; only food players carry follows the temperature.
- Most clothes in `Items.json` have no warmth or waterproof tag yet.
- There is no overheating, so nothing shows for being too hot, and snow slowing you has no HUD icon. The "first time" for the chat tips is remembered per computer, not per character.
- Not done in the sky: snow on roofs, rocks and plants, autumn leaves, and thunder. Lightning, the moon and shooting stars were checked by their tested sums, not by eye; frame rate and a packaged build were not measured.
- The temporary world clock offset described under Saving is still in the code.
- Ambient birds ignore time of day (see [Wildlife and Animals](Wildlife-and-Animals)).

---

## Related pages

- [World Map and Terrain](World-Map-and-Terrain): which levels spawn the sky driver and register weather regions
- [NPC Simulation](NPC-Simulation): the simulation clock and NPC work shifts
- [Server Persistence](Server-Persistence): world sections and checkpoints
- [Admin Suite and Debugging](Admin-Suite-and-Debugging): the `da` command system and roles
- [Wildlife and Animals](Wildlife-and-Animals)
- [Farms and Food](Farms-and-Food): seasons and crops
- [Living Towns](Living-Towns): the daily town count
- [NPC Shops and Haggling](NPC-Shops-and-Haggling): opening hours
- [Audio](Audio): weather and daylight in the soundscape
- [UI, HUD and Minimap](UI-HUD-and-Minimap): the HUD clock and weather signs
- [Stamina, Sprint and Dodge](Stamina-Sprint-and-Dodge): what cold does to stamina
- [Combat](Combat): missiles in rain and wind
- [Architecture and Modules](Architecture-and-Modules)

Source files:
- https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/World/DAWorldTime.h
- https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/World/DAWeather.h
- https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/World/DAWorldEnvironment.h
- https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/World/DAWorldEnvironmentSettings.h
- https://github.com/Raio-Core/DA/blob/master/Source/DASimulation/Public/World/DAWorldClockPersistence.h
- https://github.com/Raio-Core/DA/blob/master/Source/DA/Public/DASkyWeatherDriver.h
- https://github.com/Raio-Core/DA/blob/master/Source/DA/Public/DASkySettings.h
- https://github.com/Raio-Core/DA/blob/master/Source/DA/Public/DASkyShowComponent.h
- https://github.com/Raio-Core/DA/blob/master/Source/DA/DAMoodDirector.h
- https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Weather/DAWeatherEffects.h
- https://github.com/Raio-Core/DA/blob/master/Source/DALivelihoods/Public/Weather/DAWeatherEffectsSettings.h
- https://github.com/Raio-Core/DA/blob/master/Source/DAUI/Public/DAUIWeatherSettings.h
- https://github.com/Raio-Core/DA/blob/master/Docs/TDD/11-World-Time-and-Weather.md
