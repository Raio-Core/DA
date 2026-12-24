# Seasonal PvP Rules

One PvP rule is in force during each **competitive season** (a real-world calendar period of weeks or months). The rule tunes three systems at once: [infamy and bounties](Infamy-and-Bounties), [death loot](Zone-Risk-Tiers-and-Death-Loot) in the borderland, and player-versus-player damage. Seasons run on a UTC calendar that designers edit as data; the server switches the rule on its own and every client is told. The design goal is a world whose PvP climate changes from season to season (a "Blood Moon" where preying on the weak is twice as costly, a "Truce" where blows land softer) without code changes.

Do not confuse these with the world's weather seasons (spring, summer and so on) in `DASimulation`, which follow the in-game world clock. Competitive seasons follow the real UTC date. The code lives in the `DAGameplay` module under `Season/`, with the rule asset itself in `Infamy/DAInfamyTypes.h`.

---

## How it plays

1. A season starts on its UTC start date (the server checks the clock every 30 s, so at most 30 s late).
2. The server applies that season's rule:
   - **Infamy and bounties:** more or less infamy per kill, per zone tier; faster or slower decay; bigger or smaller automatic bounty rewards.
   - **Death loot (borderland):** a bigger or smaller share of the bag and of worn gear drops; the killer's exclusive loot window and how long remains last can change.
   - **PvP damage:** players hit each other harder or softer, by the zone tier the target stands in.
3. Every client receives the season name, description, the rule's name and description, the window, and the next season (for a countdown).
4. When the season ends, the calendar's off-season rule applies until the next season starts (neutral if none is set).

Some things a season can never do, because the zone tier is the hard rule:

- make the heartland (Safe) drop anything,
- make the wilds (Full) keep anything outside the Tether slots,
- touch the three Tether slots,
- give remains a lifetime below 10 s,
- push PvP damage above x5 (or below x0).

Changing the rule mid-season does not touch infamy already earned or bounties already posted. Only new kills and decay use the new numbers.

---

## Rules and numbers

A season rule (`UDAPvPSeasonRule`) carries three sets of numbers. Every default is neutral, so an empty rule changes nothing.

### Part 1: infamy and bounties (`FDAPvPSeasonModifiers`)

Defined in [`Infamy/DAInfamyTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAInfamyTypes.h). Read by `FDAInfamyLedger` (see [Infamy and Bounties](Infamy-and-Bounties) for the formula).

| Field | Neutral | Effect |
| --- | --- | --- |
| `SeasonId` | None | Stable ID for logs and saves ("S1_BloodMoon"). Presets use `Preset_<Name>` |
| `DisplayName`, `Description` | empty | What UI should show for the rule |
| `InfamyGainMultiplier` | 1 | Scales all infamy gained |
| `SafeZoneGapMultiplier` | 1 | Scales the weaker-victim gain in Safe zones |
| `PartialZoneGapMultiplier` | 1 | ... in Partial zones |
| `FullZoneGapMultiplier` | 1 | ... in Full zones (no effect with the default Full zone rules, whose gap multiplier is 0) |
| `SafeZoneFlatBonus` | 0 | Extra flat infamy per player kill in Safe zones |
| `PartialZoneFlatBonus` | 0 | ... in Partial zones |
| `FullZoneFlatBonus` | 0 | ... in Full zones |
| `DecayMultiplier` | 1 | Scales decay speed; 0 = no decay this season |
| `BountyRewardMultiplier` | 1 | Scales minted rewards of automatic bounties (player bounties pay what was put in) |
| `RuleTags` | empty | Free-form gameplay tags for other systems (UI banners, zone events); nothing reads them on master |

### Part 2: death loot (`FDASeasonLootModifiers`)

Defined in [`Season/DASeasonRules.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Season/DASeasonRules.h). Applied on the server to a **copy** of the zone's `FDADeathDropRules` just before each death drop.

| Field | Neutral | Applies in | Effect |
| --- | --- | --- | --- |
| `PartialInventoryDropShareMultiplier` | 1 | Partial only | Scales `InventoryDropShare`; result clamped to 0..1 |
| `PartialEquipmentDropShareMultiplier` | 1 | Partial only | Scales `EquipmentDropShare`; result clamped to 0..1 |
| `ExclusiveLootSecondsMultiplier` | 1 | Partial and Full | Scales `ExclusiveLootSeconds` |
| `ContainerLifetimeMultiplier` | 1 | Partial and Full | Scales `ContainerLifetimeSeconds`; result never below `MinContainerLifetimeSeconds` (10 s) |

`FDASeasonLootModifiers::Apply(Tier, Rules)`:
- Safe: returns at once (nothing drops there whatever the numbers say).
- Partial: shares scaled and clamped.
- Partial and Full: window and lifetime scaled.
- Bad numbers (NaN, negative) act as 0, "so a bad number can only switch something off, never blow it up".

Shares do not change in Full because the drop rules ignore shares there (everything drops).

### Part 3: PvP damage (`FDASeasonDamageModifiers`)

| Field | Neutral | Clamp |
| --- | --- | --- |
| `SafePvPDamageMultiplier` | 1 | 0..5 |
| `PartialPvPDamageMultiplier` | 1 | 0..5 |
| `FullPvPDamageMultiplier` | 1 | 0..5 |

- `MaxPvPDamageMultiplier = 5` ("a guard against typos (20 for 2.0)").
- `GetPvPMultiplier(Tier)`: the tier's value clamped to 0..5; NaN gives 1 ("a broken number must not one-shot anyone or make players unkillable by accident").
- The tier is the one the **target** stands in at the moment of the hit.

### Validation

| Check | Where |
| --- | --- |
| Every infamy multiplier and bonus is finite and >= 0 | `FDASeasonRuleSet::Validate` |
| Every loot multiplier is finite and >= 0 | `FDASeasonLootModifiers::Validate` |
| Every damage multiplier is finite, >= 0 and <= 5 | `FDASeasonDamageModifiers::Validate` |
| A season has an ID; its window ends after it starts; IDs are not repeated; windows do not overlap | `FDASeasonSchedule::Validate` |

Calendar problems are reported by editor data validation on `UDASeasonDefinition` and `UDASeasonCalendar`, and logged as errors when the calendar loads. A rule with bad numbers is logged as an error when the snapshot is built (`Season: rule '<id>' has bad numbers: ...`); the clamps above still keep it safe.

### Which rule is in force

From `UDASeasonSubsystem::BuildSnapshot` and `FDASeasonSchedule::Resolve`:

1. **Forced calendar season.** If an admin forced a key (`DA.Season.Force`, `ForceSeason`, or `StartupForcedSeason` in config) that is a calendar `SeasonId`, that season is in force (`bForced = true`). Calendar IDs win over preset names.
2. **Calendar season by clock.** Otherwise, the calendar season whose window contains the server's UTC clock. Start is inclusive, end exclusive. If windows overlap, the one that started latest wins; on a tie, the earlier entry.
3. **Forced preset.** Otherwise, if the forced key names a built-in preset (case-insensitive, with or without the `Preset_` prefix), that preset is in force (`bForced = true`, no window).
4. **Off-season.** Otherwise, with a calendar set, the calendar's `OffSeasonRule` (empty = neutral), `bOffSeason = true`.
5. **No calendar.** Otherwise the infamy part is `UDAInfamySubsystem`'s own `SeasonRule` config (captured at begin play), and loot and damage are neutral. Adding the season system therefore changes nothing until a calendar is set.

Note the order: a calendar season that is live by the clock wins over a forced **preset** (step 2 before step 3). Only a forced calendar season ID wins over the clock.

The next season (for countdowns) is always taken from the clock: the season with the earliest start after now (ties: earlier entry), ignoring empty or zero-length windows.

---

## The six example rules (presets)

Built in code by `FDASeasonPresets::Make` ([`DASeasonPresets.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Season/DASeasonPresets.cpp)) so they can be tried on a test server with `DA.Season.Force <Name>` before anyone makes assets. The code says the numbers are "placeholders until playtests; a real season should use a `UDAPvPSeasonRule` asset". `EDASeasonRulePreset` also has `Neutral` (seven values in all).

| Preset (console name) | Display name | In-game description | Modifiers set |
| --- | --- | --- | --- |
| `BloodMoon` | Blood Moon | "Preying on the weak in the borderland is twice as infamous, and the guard pays more for outlaws." | `PartialZoneGapMultiplier = 2.0`, `BountyRewardMultiplier = 1.5` |
| `Truce` | Truce | "Blows between players land softer outside the wilds and the borderland gives up less. Breaking the truce is remembered." | `SafePvPDamageMultiplier = 0.5`, `PartialPvPDamageMultiplier = 0.5`, `PartialInventoryDropShareMultiplier = 0.5`, `PartialEquipmentDropShareMultiplier = 0.5`, `InfamyGainMultiplier = 1.5` |
| `WardensWatch` | Wardens' Watch | "Wardens patrol the wilds this season: every player killed there is remembered." | `FullZoneFlatBonus = 15` |
| `Plunder` | Plunder | "The borderland gives up more of what the fallen carry, and remains are open to all sooner." | `PartialInventoryDropShareMultiplier = 1.5`, `PartialEquipmentDropShareMultiplier = 2.0`, `ExclusiveLootSecondsMultiplier = 0.5` |
| `IronSkin` | Iron Skin | "Players take a quarter less damage from each other everywhere, and remains linger longer." | `SafePvPDamageMultiplier = 0.75`, `PartialPvPDamageMultiplier = 0.75`, `FullPvPDamageMultiplier = 0.75`, `ContainerLifetimeMultiplier = 1.5` |
| `HuntingSeason` | Hunting Season | "Bounties posted by the guard pay double, and infamy fades at half speed." | `BountyRewardMultiplier = 2.0`, `DecayMultiplier = 0.5` |
| `Neutral` | No season rule | (none) | nothing |

### What each preset does with the default rules

Using the default infamy rules (base 40, Safe x2 + 60 flat, Partial x1, Full x0; bounties 50/150/400; decay 20/h) and the default drop rules (Partial 50 % bag, 25 % gear, 60 s window, 600 s remains; Full 0 s window, 600 s remains):

| Preset | Infamy | Bounties | Loot | PvP damage |
| --- | --- | --- | --- | --- |
| Blood Moon | Partial: 80 (25 % gap) to 240 (100 % gap), was 40 to 120. Safe and Full unchanged | 75 / 225 / 600 | unchanged | unchanged |
| Truce | Every gain x1.5: Safe flat crime 90, Partial 60 to 180 | unchanged | Partial bag 25 %, gear 12.5 % | x0.5 in Safe and Partial, x1 in Full |
| Wardens' Watch | Full: 15 per player kill (normally 0), whatever the power gap; still none for outlaw victims, associates, self-defence or sieges | unchanged | unchanged | unchanged |
| Plunder | unchanged | unchanged | Partial bag 75 %, gear 50 %, window 30 s; Full window stays 0 | unchanged |
| Iron Skin | unchanged | unchanged | Remains last 900 s in Partial and Full | x0.75 everywhere |
| Hunting Season | Decay 10 per hour | 100 / 300 / 800 | unchanged | unchanged |

The season tests check several of these directly: Blood Moon doubles borderland infamy, Wardens' Watch gives 15 per kill in the wilds, Plunder turns 50 % / 25 % into 7500 / 5000 basis points, Truce halves heartland damage and leaves the wilds at 1, Hunting Season doubles automatic bounties.

---

## How it works

### Pieces

| Type | File | What it is |
| --- | --- | --- |
| `UDAPvPSeasonRule` | [`Infamy/DAInfamyTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Infamy/DAInfamyTypes.h) | The rule asset: `Modifiers` (infamy), `Loot`, `Damage` |
| `FDAPvPSeasonModifiers` | same | Infamy and bounty numbers |
| `FDASeasonLootModifiers`, `FDASeasonDamageModifiers` | [`Season/DASeasonRules.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Season/DASeasonRules.h) | Loot and damage numbers, plain data |
| `FDASeasonWindow`, `FDASeasonResolution`, `FDASeasonSchedule` | same | Pure calendar rules: active, next, forced, validation |
| `FDASeasonRuleSet`, `EDASeasonRulePreset`, `FDASeasonPresets` | [`Season/DASeasonPresets.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Season/DASeasonPresets.h) | A rule as plain data, and the built-in example rules |
| `UDASeasonDefinition`, `UDASeasonCalendar` | [`Season/DASeasonTypes.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Season/DASeasonTypes.h) | Data assets: one season, and the calendar of seasons |
| `FDASeasonSnapshot` | same | What clients know about the season |
| `UDASeasonSubsystem` | [`Season/DASeasonSubsystem.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Season/DASeasonSubsystem.h) | Server: resolves and applies the rule. Clients: read-only access |
| `ADASeasonState` | [`Season/DASeasonState.h`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Public/Season/DASeasonState.h) | `AInfo` actor that replicates the snapshot to everyone |

### How a rule reaches each system

```mermaid
flowchart LR
    Cal[UDASeasonCalendar + UTC clock + forced key] --> Sub[UDASeasonSubsystem::BuildSnapshot]
    Sub --> Snap[FDASeasonSnapshot.Rule]
    Snap -->|copy into transient UDAPvPSeasonRule, SetSeasonRule| Inf[UDAInfamySubsystem]
    Snap -->|SetDeathDropRulesModifier lambda: Loot.Apply| Zone[UDAZoneRiskSubsystem death drops]
    Snap -->|GetPvPDamageMultiplier| Dmg[UDAExecCalc_Damage]
    Snap -->|GetPvPDamageMultiplier <= 0 blocks| Exec[Heavy-attack executions in DACombatHit]
    Snap -->|SetSnapshot| State[ADASeasonState] -->|replicated| Clients
```

- **Infamy and bounties.** `Apply` copies the rule into a transient `UDAPvPSeasonRule` (`InfamyRuleCopy`) and calls `UDAInfamySubsystem::SetSeasonRule`, which copies the `Modifiers` out. The infamy maths is unchanged.
- **Death loot.** At begin play the season subsystem installs a lambda with `UDAZoneRiskSubsystem::SetDeathDropRulesModifier` that calls `Active.Rule.Loot.Apply(Tier, Rules)` on the copy of the drop rules for each death. It removes the hook in `Deinitialize`.
- **PvP damage.** `UDAExecCalc_Damage` ([`DAExecCalc_Damage.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Effects/DAExecCalc_Damage.cpp)) multiplies damage by `UDASeasonSubsystem::GetPvPDamageMultiplier(SourceAvatar, TargetAvatar)` just before damage reduction is applied.
- **Executions.** `DACombatHit.cpp` refuses a heavy-attack execution when `GetPvPDamageMultiplier(Attacker, Target) <= 0` ("where players can't hurt each other, no executions").

`GetPvPDamageMultiplier(Source, Target)` returns 1 unless all of these hold: both actors exist and differ, this is not a client, a season subsystem exists, the active damage modifiers are not neutral, both resolve to player states (pawn, player state or controller), and the two player states differ. Then it returns `GetPvPMultiplier` for the tier at the target's location (Safe if there is no zone subsystem).

### The subsystem's life cycle

- **`Initialize`**: depends on `UDAInfamySubsystem` and `UDAZoneRiskSubsystem`. Loads `Calendar` synchronously (a failed load logs a warning and means "no seasons"), validates its windows and logs each problem as an error, creates the transient `InfamyRuleCopy`, reads `StartupForcedSeason` into the forced key.
- **`OnWorldBeginPlay`** (server only): captures the infamy subsystem's config season modifiers (for the no-calendar case), installs the death-drop hook, warns if `StartupForcedSeason` is set, finds or spawns the one `ADASeasonState`, runs `Refresh(true)` and starts a timer that runs `Refresh(false)` every `max(1, CheckIntervalSeconds)` seconds.
- **`Refresh(bApplyAlways)`**: builds a snapshot; applies it when forced to, when nothing is active yet, or when `IsSameAs` says something a player would notice changed (season ID, rule ID, window, next season and start).
- **`Apply`**: stores the snapshot, pushes the rule to infamy, publishes to `ADASeasonState`, logs `Season: '<id>' (forced|calendar[, off-season]), rule '<rule id>'; next '<id>' at <unix>`, and broadcasts `OnSeasonChangedNative` and `OnSeasonChanged`.
- **`Deinitialize`**: clears the timer, removes the drop hook, clears delegates.

### The clock

`GetServerUnixNow()` = `FDateTime::UtcNow().ToUnixTimestamp()` + a dev offset (`DevClockOffsetSeconds`, changed only by `DA.Season.AdvanceClock`). This is the real UTC clock, not the world clock.

### Snapshot (`FDASeasonSnapshot`)

| Field | Meaning |
| --- | --- |
| `SeasonId`, `SeasonName`, `SeasonDescription` | The season in force; None off-season or with no calendar. For a forced preset, the preset's rule ID and display name |
| `StartUnix`, `EndUnix` | Window in UTC Unix seconds; both 0 off-season and for a forced preset |
| `NextSeasonId`, `NextSeasonName`, `NextStartUnix` | Next season for a countdown; None and 0 when nothing is scheduled |
| `ServerUnixAtBuild` | Server time when this was built |
| `bForced` | An admin forced this season or rule |
| `bOffSeason` | A calendar is set and no season is running |
| `Rule` | `FDASeasonRuleSet` in force (infamy, loot, damage) |

---

## Server authority and replication

- Only the server resolves and applies the season. Nothing a client sends is read.
- `ADASeasonState` (`NotPlaceable`, display name "DA Season State") is spawned once per world by the server subsystem. Its `Snapshot` is `ReplicatedUsing = OnRep_Snapshot` to everyone. `SetSnapshot` is ignored anywhere but the server. There is no RPC and no setter a client can reach. A second state actor is ignored with a warning.
- On a client, `OnRep_Snapshot` calls `UDASeasonSubsystem::HandleReplicatedSnapshot`, which stores it and fires `OnSeasonChanged`.
- `GetActiveSeason()` works on clients (empty until the first replication; check `HasSeasonInfo()`).
- `GetPvPDamageMultiplier` always returns 1 on clients.

For a countdown that does not trust the client clock, use `NextStartUnix - ServerUnixAtBuild` minus the seconds since the snapshot arrived.

---

## Data assets, settings and content

### Config

`UDASeasonSubsystem` is `UCLASS(Config = Game)`:

```ini
[/Script/DAGameplay.DASeasonSubsystem]
Calendar=/Game/DarkAge/Seasons/DA_SeasonCalendar.DA_SeasonCalendar
CheckIntervalSeconds=30
StartupForcedSeason=
```

| Key | Default | Meaning |
| --- | --- | --- |
| `Calendar` | unset | `UDASeasonCalendar`; unset means no seasons |
| `CheckIntervalSeconds` | 30 | Seconds between clock checks (minimum 1); a season starts at most this late |
| `StartupForcedSeason` | empty | A season ID or preset name forced at startup, for test servers. Empty for live servers |

The repo's `Config/*.ini` does not set this section on master, so out of the box there is no calendar: infamy uses its own `SeasonRule` config (also unset, so neutral) and loot and damage are neutral.

The infamy subsystem's own season setting, used only when no calendar and no force are in charge:

```ini
[/Script/DAGameplay.DAInfamySubsystem]
SeasonRule=/Game/DarkAge/Infamy/Seasons/DA_Season_S1.DA_Season_S1
```

### Data assets

| Asset class | Properties |
| --- | --- |
| `UDAPvPSeasonRule` | `Modifiers` (`FDAPvPSeasonModifiers`, shown inline; its `SeasonId` and `DisplayName` name the rule), `Loot` (`FDASeasonLootModifiers`), `Damage` (`FDASeasonDamageModifiers`) |
| `UDASeasonDefinition` | `SeasonId` (never reuse one), `DisplayName`, `Description`, `StartUtc` (inclusive), `EndUtc` (exclusive), `Rule` (empty = neutral season) |
| `UDASeasonCalendar` | `Seasons` (array of definitions, any order), `OffSeasonRule` (between seasons and before the first; empty = neutral) |

Dates are UTC. The editor's date picker shows no time zone, so type the UTC time (the header's example: an 18:00 start in Denver winter is 01:00 UTC the next day).

Editor validation:
- `UDASeasonDefinition::IsDataValid`: checks its own window and its rule's numbers.
- `UDASeasonCalendar::IsDataValid`: empty entries ("Season entry N is empty."), missing or repeated IDs, empty windows, overlaps, and the off-season rule's numbers.

### Making a season in the editor

1. Create a `DAPvPSeasonRule` data asset. Fill in `Modifiers` (set `SeasonId` and `DisplayName`), `Loot` and `Damage`.
2. Create a `DASeasonDefinition` per season: `SeasonId`, name, description, `StartUtc`, `EndUtc` (in UTC), and the rule.
3. Create one `DASeasonCalendar` listing the seasons, and optionally an off-season rule. Run data validation on it.
4. Point `[/Script/DAGameplay.DASeasonSubsystem] Calendar=` at the calendar.
5. On a test server, check with `DA.Season.Dump` and step forward with `DA.Season.AdvanceClock`.

---

## Saving

Nothing is saved. The calendar is data and the clock is real time, so a restart works out the same season. A forced season and the dev clock offset last until the server restarts. Infamy, bounties and drops that a season affected are saved by their own systems.

---

## Console and admin commands

Dev console commands, defined in [`DASeasonSubsystem.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Season/DASeasonSubsystem.cpp). They exist only outside Shipping builds and must run on the server (dedicated server console or listen server); on a client they log "run this on the server".

| Command | Arguments | Does |
| --- | --- | --- |
| `DA.Season.Dump` | none | Logs the season clock and offset, the calendar, the forced key and every number of the active rule |
| `DA.Season.Force` | `<SeasonId or Preset>` | Forces a calendar season or a built-in rule (BloodMoon, Truce, WardensWatch, Plunder, IronSkin, HuntingSeason, Neutral) until cleared. Unknown names log a warning and change nothing |
| `DA.Season.Clear` | none | Hands the season back to the calendar |
| `DA.Season.AdvanceClock` | `<Seconds>` | Moves the season clock (not the world clock); negative goes back. Re-checks the season at once |

The same actions are Blueprint callable (authority only): `ForceSeason(FName)`, `ClearForcedSeason()`. There is no `da` admin-suite command for seasons on master.

---

## Tests

[`Source/DAGameplay/Private/Tests/DASeasonTests.cpp`](https://github.com/Raio-Core/DA/blob/master/Source/DAGameplay/Private/Tests/DASeasonTests.cpp), filter `DA.Gameplay.Season`:

| Test | Covers |
| --- | --- |
| `DA.Gameplay.Season.Schedule.ActiveSeasonByClock` | Start inclusive, end exclusive, gaps |
| `DA.Gameplay.Season.Schedule.NextSeason` | Countdown target |
| `DA.Gameplay.Season.Schedule.OverlapLatestStartWins` | Overlap rule |
| `DA.Gameplay.Season.Schedule.ForcedSeasonWinsOverClock` | Forced calendar season |
| `DA.Gameplay.Season.Schedule.ValidateReportsCalendarProblems` | Missing ID, repeated ID, empty window, overlap |
| `DA.Gameplay.Season.Loot.TierStaysTheHardRule` | Heartland drops nothing, wilds drop everything, whatever the season |
| `DA.Gameplay.Season.Loot.BorderlandSharesScaleAndClamp` | Shares scale and clamp to 1 |
| `DA.Gameplay.Season.Loot.BadNumbersSwitchOffNotBlowUp` | NaN and negatives act as 0 |
| `DA.Gameplay.Season.Damage.PvPMultiplierByZone` | Per-tier multiplier |
| `DA.Gameplay.Season.Damage.BadNumbersAreClamped` | 0..5 clamp, NaN = 1 |
| `DA.Gameplay.Season.Rule.ValidateCoversAllThreeParts` | Validation of infamy, loot and damage |
| `DA.Gameplay.Season.Presets.AllValidAndDistinct` | Seven presets, valid, `Preset_<Name>` IDs |
| `DA.Gameplay.Season.Presets.FindByName` | Exact, any case, with prefix, unknown |
| `DA.Gameplay.Season.Presets.ExampleRulesReachTheirSystems` | Each preset changes infamy, loot or damage as described |

`DA.Gameplay.Infamy.Gain.SeasonRuleModifiesGain` and `DA.Gameplay.Infamy.Power.Skill.ZoneAndSeasonStillApply` test seasons from the infamy side. Run them all with the filter `DA.` (with the dot); see [Build and Test Guide](Build-and-Test-Guide).

---

## Known gaps and open work

- **No season UI.** No widget shows the season or a countdown yet; `GetActiveSeason`, `HasSeasonInfo` and `OnSeasonChanged` are there for one.
- **No calendar or rule assets in config.** Out of the box nothing is in force; seasons need a calendar asset (or `StartupForcedSeason` / `DA.Season.Force` on a test server).
- **Mid-season changes are not retroactive.** Infamy already earned and bounties already posted keep their numbers.
- **Damage reads the zone at the moment of the hit**, so a fight across a zone edge can change damage mid-fight.
- **`RuleTags` are not read** by any system on master.
- **Numbers are placeholders** until playtests.

---

## Related pages

- [Infamy and Bounties](Infamy-and-Bounties)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [Combat](Combat) (damage calculation and executions)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [Build and Test Guide](Build-and-Test-Guide)
