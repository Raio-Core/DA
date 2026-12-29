# 14 · Admin and debug suite

Status: **UNBUILT**. Written in the cloud without an Unreal compiler; nothing here has been compiled or run.
Branches `feature/admin-core` (piece 1) `feature/admin-world` (piece 2, world commands) and `feature/admin-spawn` (piece 3, spawning and game state). Module `DAAdmin`, loaded by every target.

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
| `da role <player> <none/mod/gm/dev/owner>` | Developer | Give a role, saved across restarts (`none` removes it). |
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
| `da enemies [filter]` | Developer | Enemy and animal IDs. |
| `da spawn <id> [count]` | Developer | Spawn enemies or animals where you look (`da spawn wolf 5`, `da spawn Animal_Deer 8`). The prefix can be left off. |
| `da despawn [target / <radius m> / spawned]` | Developer | Remove enemies and animals with no loot. |
| `da killall [radius m]` | Developer, **dev builds only** | Kill enemies and animals around you (normal death, loot drops). |
| `da npc <faction> <role> [count] [region]` | Developer | Add living NPCs to the simulation, home where you look. Region comes from the nearest living NPC unless named. |
| `da factions` | Moderator | Faction IDs. |
| `da standing [faction] [value / +n / -n] [player]` | Developer | Show or set faction standing (no limit either way). |
| `da lockouts [player / id:netid]` | Moderator | Who is locked out of which dungeon's boss, and for how long. |
| `da clearlockout <me / player / id:netid / all> [dungeon id]` | Game Master | Lift boss lockouts. Off switch in Project Settings > DarkAge Dungeons. |
| `da quests [region / refresh]` | Moderator | Quest boards, one board's offers, or refill them all now. |
| `da quest <accept / abandon> <id> [player]` | Developer | Give or drop a quest. |

Player names match exactly first, then by a unique part of the name. Quote names with spaces.

## Moderation (saved)

Saved by the server in `Saved/DAAdmin/Moderation.json`, so they survive restarts. Online players by name; anyone
(online or offline) by `id:<net id>` (from `da players`, `da bans` or the audit log). Durations: `30m`, `2h`, `7d`, or
`perm`. Staff can only ban or mute players below their own role, never themselves.

| Command | Role | What it does |
|---|---|---|
| `da ban <player / id:netid> <length / perm> [reason]` | Moderator | Ban; kicks them now if online, refuses them at login until it runs out. |
| `da unban <name / netid>` | Moderator | Lift a ban. |
| `da bans` | Moderator | Bans that have not run out. |
| `da mute <player / id:netid> <length / perm> [reason]` | Moderator | Mute. Nothing reads it yet: chat calls `UDAAdminSubsystem::IsMuted` once chat exists. |
| `da unmute <name / netid>` / `da mutes` | Moderator | Lift a mute / list mutes. |
| `da roles` | Developer | Roles given with `da role` (saved). Settings `Grants` are separate and not listed. |

## Admin panel (F10)

Staff press **F10** (Project Settings > DarkAge Admin > Panel Key) to open a panel on the right of the screen.
Module `DAAdminUI` (client-only). Tabs: **Quick** (fly, ghost, god, heal, speed, teleport to aim, kill/remove around
you, info, plus any Custom Buttons from settings), **Players** (online list with Select/Go to/Bring/Heal, actions and
roles for the selected player), **World** (time of day, time speed, skip, weather, quest boards), **Spawn** (every
enemy and animal as a button with a count and filter, give item by ID, coin), **Help**. A command line takes any
command (Enter), and a log shows results. Every button is just a command line sent through `RunCommand`, so the
server checks roles exactly as for the console; hover a button to see its command. Ordinary players get nothing on F10.

## Inspect

- `da inspect` (Game Master): sheet for what you look at. NPC body: ID, name, title, sex, rank, faction, archetype and
  role, home, current action and recipe, food/rest/safety, starving time, coin, bag, family. Enemy: ID, class, health,
  brain state. Player: role, ID, vitals, location, god/move/speed, coin, bag, faction standing. Anything else: class,
  location, owner. Also `da inspect me`, `da inspect <player>`, `da inspect npc <id>`.
- `da npcset <target | id> <food | rest | safety | coin> <value>` (Developer): change a living NPC to test reactions.

## Building blocks, bookmarks and test states

Files live on the server under `Saved/DAAdmin/<map>/` (bookmarks, props) and `Saved/DAAdmin/TestStates/`. The panel
has a **Build** tab with a Name field and buttons for all of these.

- **Bookmarks** (Game Master): `da mark <name> [note]`, `da marks`, `da go <name>`, `da unmark <name>`. Per map,
  shared by all staff.
- **Test states** (Developer, dev builds only): `da state save <name>` stores your position, bag, coin, sky hour and
  weather; `da state load <name>` puts them all back (bag and coin are replaced through the save system's restore
  path; position is skipped on a different map); `da state list`, `da state delete <name>`.
- **Block-out props** (Developer): `da place <cube|sphere|cylinder|cone|plane|/mesh/path> [scale]` places a prop where
  you aim, snapped to the grid and sitting on the surface, and selects it. `da select` (aimed prop), `da nudge x y z
  [cm]` (grid steps by default), `da rot <yaw> [pitch] [roll]` (snapped), `da scale <f>`, `da dup [x y z]`, `da del`.
  `da props save|load|clear|list` keeps a map's props in JSON. Only props placed this way can be selected; level
  geometry is never moved. Settings: Place Grid, Rotation Snap, Prop Aliases, Max Props.

## Debug overlays

`da overlay <npcs|enemies|players|sim|perf|nav|all|off> [on|off]` (Developer, dev builds only; the layer name toggles).
The server gathers, every `OverlayInterval` (0.5 s), the closest `MaxOverlayLabels` labels within `OverlayRadius`
of the staff member and sends them only to that person; the client draws them with `UDebugDrawService`.

- **npcs**: over each simulated NPC body: name and ID, faction, current action, food/rest/safety, coin.
- **enemies**: enemy or animal ID, health, brain state (idle, chasing, attacking, returning).
- **players**: name, role, health.
- **sim** (HUD): NPCs alive/total, days simulated, time ratio, step; world day, sky and world hour.
- **perf** (HUD): server frame time, actor count, connections; client fps and ping.
- **nav**: toggles the nav mesh view on your client (needs nav data on the client, as in PIE or a listen server).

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
2. ~~Spawning~~ (piece 3). Left for later: infamy edits (the ledger has no setter yet) and force-completing a
   quest (needs a referee hook in DAQuests).
3. ~~Admin panel~~ (piece 4, module `DAAdminUI`). Bookmarks get buttons with piece 7.
4. ~~Debug overlays~~ (piece 5). Later: AI paths, settlement and region bounds, per-class actor counts.
5. ~~Inspect~~ (piece 6). Later: NPC memories and relationship edges in the sheet, player quest list.
6. ~~Building blocks and test states~~ (piece 7). Later: a gizmo-style mouse drag, and exporting props to a level.
7. ~~Saved roles, bans and mutes~~ (piece 8, JSON in `Saved/DAAdmin/`). Later: move to the backend database once it
   is chosen (one file per game server today), and wire `IsMuted` into chat when chat exists.
8. Towns: `da towns`, `da town <region>` and, in development builds, `da refound <region>`. See `15-Living-Towns.md`.
