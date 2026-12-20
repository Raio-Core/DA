# 14 · Seasonal PvP Rules

[← Wiki Home](../Wiki/Home.md) | [Infamy and Bounties](09-Infamy-and-Bounties.md) | [Zone Risk and Death Loot](08-Zone-Risk-and-Death-Loot.md)

One PvP rule is in force each **competitive season** (a calendar period of weeks or months). The rule tunes three
systems at once: infamy and bounties, death loot in the borderland, and player-versus-player damage. Seasons run on
a UTC calendar that designers edit as data; the server switches the rule on its own and every client is told.

Not to be confused with the world's weather seasons in `DASimulation` (spring, summer and so on). Those follow the
world clock; competitive seasons follow the real-world UTC date.

## Pieces

| Type | File | What it is |
| --- | --- | --- |
| `UDAPvPSeasonRule` | `Infamy/DAInfamyTypes.h` | The rule asset. Already held infamy numbers; now also `Loot` and `Damage` |
| `FDASeasonLootModifiers`, `FDASeasonDamageModifiers` | `Season/DASeasonRules.h` | Loot and damage numbers, plain data |
| `FDASeasonSchedule`, `FDASeasonWindow` | `Season/DASeasonRules.h` | Pure calendar rules: active season, next season, forced season, validation |
| `FDASeasonRuleSet`, `FDASeasonPresets` | `Season/DASeasonPresets.h` | A rule as plain data, and six example rules built in code |
| `UDASeasonDefinition`, `UDASeasonCalendar` | `Season/DASeasonTypes.h` | Data assets: one season (name, UTC start and end, rule), and the calendar of seasons |
| `FDASeasonSnapshot` | `Season/DASeasonTypes.h` | What clients know: season, rule, window, next season, forced and off-season flags |
| `UDASeasonSubsystem` | `Season/DASeasonSubsystem.h` | Server: resolves and applies the rule. Clients: read-only access |
| `ADASeasonState` | `Season/DASeasonState.h` | Spawned by the server, replicates the snapshot to everyone |

## How a rule reaches each system

- **Infamy and bounties.** The subsystem copies the rule into a transient `UDAPvPSeasonRule` and calls
  `UDAInfamySubsystem::SetSeasonRule`. The infamy maths is unchanged (see doc 09).
- **Death loot.** `UDAZoneRiskSubsystem::SetDeathDropRulesModifier` (new, a few lines) lets the subsystem change a
  copy of the zone's `FDADeathDropRules` before each death drop. The tier stays the hard rule: the heartland never
  drops, the wilds always drop everything outside the Tether slots, and the Tether slots never drop. A season only
  moves the borderland shares (clamped to 0..1), the exclusive loot window and how long remains last (never below 10 s).
- **PvP damage.** `UDAExecCalc_Damage` multiplies by `UDASeasonSubsystem::GetPvPDamageMultiplier(SourceAvatar,
  TargetAvatar)` just before damage reduction. It is 1 unless both sides are different players and the rule scales
  the zone tier the target stands in. It is clamped to 0..5 and a NaN counts as 1. Always 1 on clients.

## Which rule is in force

1. A season forced by an admin (`DA.Season.Force`, `ForceSeason`, or `StartupForcedSeason` in config): a calendar
   season ID, or a preset name if no season has that ID.
2. Otherwise the calendar season whose window contains the UTC clock. Start is inclusive, end exclusive. If windows
   overlap (data validation reports it), the one that started latest wins.
3. Otherwise, between seasons, the calendar's `OffSeasonRule` (empty means neutral).
4. With no calendar and nothing forced, the subsystem leaves `UDAInfamySubsystem`'s own `SeasonRule` config in place
   and loot and damage stay neutral. Adding this system changes nothing until a calendar is set.

The clock is checked every `CheckIntervalSeconds` (30 by default), so a season starts at most that late.

## Example rules (presets)

Built in code so they can be tried on a test server before anyone makes assets (`DA.Season.Force <Name>`).
Numbers are placeholders until playtests.

| Preset | Infamy and bounties | Loot | PvP damage |
| --- | --- | --- | --- |
| `BloodMoon` | Borderland weaker-victim infamy x2, automatic bounties x1.5 | | |
| `Truce` | All infamy x1.5 | Borderland shares x0.5 | x0.5 in heartland and borderland |
| `WardensWatch` | +15 infamy per player kill in the wilds (normally 0) | | |
| `Plunder` | | Borderland bag x1.5, worn gear x2, exclusive window x0.5 | |
| `IronSkin` | | Remains last x1.5 | x0.75 everywhere |
| `HuntingSeason` | Automatic bounties x2, infamy fades at half speed | | |
| `Neutral` | | | |

## Making a season (editor)

1. Create a `DAPvPSeasonRule` data asset, fill in `Modifiers` (its `SeasonId` and `DisplayName` name the rule),
   `Loot` and `Damage`.
2. Create a `DASeasonDefinition` per season: `SeasonId` (never reuse one), name, description, `StartUtc`, `EndUtc`
   (type UTC; the date picker has no time zone) and the rule.
3. Create one `DASeasonCalendar` listing the seasons, and optionally an off-season rule. Run data validation on it:
   it reports missing or repeated IDs, empty windows and overlaps.
4. Point the config at the calendar:

```ini
[/Script/DAGameplay.DASeasonSubsystem]
Calendar=/Game/DarkAge/Seasons/DA_SeasonCalendar.DA_SeasonCalendar
CheckIntervalSeconds=30
StartupForcedSeason=
```

## Clients and UI

`UDASeasonSubsystem::GetActiveSeason()` works on clients (empty until the first replication; check `HasSeasonInfo`),
and `OnSeasonChanged` fires when the season arrives or changes. Show `Rule.Infamy.DisplayName` and `Description` for
the rule, `SeasonName` for the season, and count down with `NextStartUnix - ServerUnixAtBuild` plus the seconds
since the snapshot arrived, so a wrong client clock doesn't matter. Nothing on the client can change the season.

## Saving

Nothing is saved: the calendar is data and the clock is real time, so a restart works out the same season. A
forced season and the dev clock offset last until the server restarts.

## Testing

```
UnrealEditor-Cmd.exe "<path>\DA.uproject" -ExecCmds="Automation RunTests DA.Gameplay.Season;Automation RunTests DA.Gameplay.Infamy;Automation RunTests DA.Gameplay.ZoneRisk;Quit" -unattended -nopause -nullrhi -nosound -stdout
```

Dev console commands (not in shipping builds, run on the server):

| Command | Does |
| --- | --- |
| `DA.Season.Dump` | Logs the calendar, the season clock and every number of the active rule |
| `DA.Season.Force <SeasonId or Preset>` | Forces a calendar season or a preset until cleared |
| `DA.Season.Clear` | Hands the season back to the calendar |
| `DA.Season.AdvanceClock <Seconds>` | Moves the season clock (not the world clock); negative goes back |

## Known gaps

- Changing the rule mid-season does not touch infamy already earned or bounties already posted; only new kills and
  decay use the new numbers.
- The damage multiplier reads the target's zone at the moment of the hit, so a fight across a zone edge can change
  damage mid-fight.
- No UI widget shows the season yet; the snapshot and the event are there for one.
