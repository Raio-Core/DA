# 14 · Admin and debug suite

Status: **UNBUILT**. Written in the cloud without an Unreal compiler; nothing here has been compiled or run.
Branches `feature/admin-core` (piece 1) and `feature/admin-world` (piece 2, world commands). Module `DAAdmin`, loaded by every target.

## How to use it

Press `~` and type `da help`. In the editor (PIE) and in single-player you are a **Developer** automatically.

| Command | Who | What |
|---|---|---|
| `da help [command]` | everyone | Lists what your role can run; explains one command. |
| `da whoami` | everyone | Your name, role and player ID. |
| `da where [player]` | Moderator | Location you can paste into `da tp`. |
| `da players` | Moderator | Everyone online with role, ID, location, ping. |
| `da goto <player>` / `da bring <player>` | Moderator | Teleport to someone, or them to you. |
| `da kick <player> [reason]` | Moderator | Disconnect someone. |
| `da tp <x> <y> <z>` / `da tp <player>` / `da tp target` | Game Master | Teleport (target = where you look). |
| `da tpf [cm]` | Game Master | Jump forward along your view. |
| `da fly` / `da ghost` / `da walk` | Game Master | Fly, fly through walls, back to normal. Space rises, Left Ctrl sinks. |
| `da speed <x>` | Game Master | Multiply walk and fly speed. |
| `da heal [me/target/player]` | Game Master | Fill health, shield, stamina, mana. |
| `da takecoin <amount> [player]` | Game Master | Remove coin. |
| `da role <player> <none/mod/gm/dev/owner>` | Developer | Give a role until the server restarts. |
| `da god [on/off] [player]` | Developer, **dev builds only** | No damage. |
| `da kill [target/me/player]` | Developer, **dev builds only** | Kill what you look at. |
| `da coin <amount> [player]` | Developer, **dev builds only** | Add coin (`250`, `5s`, `"3l 4s 2d"`). |
| `da give <item id> [count] [player]` | Developer, **dev builds only** | Put items in a bag. |
| `da clock` | Moderator | Day, season, sky time, world time, time speed. |
| `da sim` | Moderator | NPC simulation: running, living/total NPCs, simulated time, speed. |
| `da time <hour or hh:mm>` | Developer | Move the sun and moon (`da time 21:30`). |
| `da weather [state] [0-1] [length] [region]` | Developer | No args lists every region's weather. `da weather storm 0.8 3h reach`. No region = everywhere. Holds for the length (default 6 world hours), then the seeded weather carries on. |
| `da skip <length>` | Developer, **dev builds only** | Skip world time (`30m`, `6h`, `2d`, `"1d 6h"`): date, season, moon, weather jump. NPCs are not fast-forwarded. |
| `da timescale <ratio / pause / reset>` | Developer, **dev builds only** | World seconds per real second for everything; `pause` stops the world. |

Player names match exactly first, then by a unique part of the name. Quote names with spaces.

## Rules worth knowing

- **Server decides everything.** The client only sends the typed line. The server looks up the caller's role,
  checks the command, runs it and sends back the result. A client editing its own ini gains nothing.
- **Roles** (lowest to highest): Player, Moderator, Game Master, Developer, Owner. Staff can only act on players
  with a lower role than their own (Owner can act on anyone). `da role` can only give roles below your own.
- **Shipping builds.** `god`, `kill`, `coin` and `give` are compiled out (`DA_WITH_DEV_CHEATS=0`). The automatic
  PIE/standalone/listen-host roles also do nothing in Shipping; only `Grants` in settings give roles there.
- **Designer options** in Project Settings > Game > DarkAge Admin: standing grants by player ID, development role
  rules, per-command overrides (raise/lower the role, or switch a command off), rate limit, trace distance, fly speed
  and keys, on-screen results, audit log.
- **Audit log.** Every staff command (who, role, line, result) goes to the log and to `Saved/Logs/DAAdminAudit.log`
  on the server. Refused attempts by ordinary players are not logged unless `bAuditPlayerAttempts` is on, and
  players get the same "Unknown command" answer for commands they may not use, so they cannot probe.
- **Other modules add commands** with `FDAAdminRegistry::Get().Register({...})` in their module startup.
- **God mode** reuses the `State.Invulnerable` tag that dodge i-frames use (counted loose tag, so they don't clash).
  **Kill** goes through the new `UDAAttributeSet::ForceOutOfHealth`, so death and respawn run as for a real hit.

## Next pieces (one PR each, in this order unless Raioix changes it)

1. ~~World commands~~ (piece 2). Server hooks added: `ADAWorldEnvironment::AdminSetSkyHour / AdminAdvanceWorldTime /
   AdminSetTimeRatio / AdminForceWeather`, `UDANpcSimulationSubsystem::SetTimeRatio`, `FDAWeatherTimeline::ForceCurrent`.
   NPC mood and drive edits moved to Inspect, where you pick the NPC first.
2. **Spawning.** `da spawn enemy|animal|npc <id> [count]`, `da despawn target`, `da killall [radius]`, faction standing
   and infamy edits, quest grant/complete/reset.
3. **Admin panel (DAUI).** A C++-built window (F10) for staff: player list with buttons, teleport bookmarks, item and
   enemy pickers with search, time/weather sliders, all calling the same `RunCommand` pipe. Hidden for players.
4. **Debug overlays.** Toggleable world-space and HUD overlays: NPC state above heads (action, drives, errand),
   navmesh and paths, settlement and region bounds, sim tick and step count, server frame time, net stats, actor
   counts per class. Client asks, server streams only to staff.
5. **Inspect.** `da inspect target` opens a read-only sheet: NPC record (memory, relationships, purse, inventory),
   enemy brain state, player inventory/wallet/quests.
6. **Building blocks and test states.** Placement helpers (grid/rotation snap, surface align, duplicate, nudge) for
   level dressing in game, saved teleport bookmarks per map, and quick save/load of a named test state (position,
   bag, purse, time, weather) so a bug can be reproduced in one command.
7. **Persistence for roles and bans.** Grants and bans stored with the server save instead of only ini, plus
   `da ban`/`da mute` with durations, once the backend is chosen.
