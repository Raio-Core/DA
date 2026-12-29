# Admin Suite and Debugging

DarkAge ships its own in-game admin and debug suite so the game can be built, tested and moderated from inside a running session: on a dedicated server, a listen server, single-player or Play In Editor. It has two modules. `DAAdmin` (loaded by **every** target, because commands run on the server and are typed on the client) holds the `da` console command, the permission roles, all 81 registered commands, saved bans, mutes and roles, the audit log, debug overlays, inspect sheets, bookmarks, test states and block-out props. `DAAdminUI` (client-only) holds the F10 staff panel and the notice that tells a removed player why. Every command is decided on the server: the client only ever sends the typed line.

Source: [Source/DAAdmin](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin), [Source/DAAdminUI](https://github.com/Raio-Core/DA/blob/master/Source/DAAdminUI). Design note: [Docs/TDD/14-Admin-and-Debug.md](https://github.com/Raio-Core/DA/blob/master/Docs/TDD/14-Admin-and-Debug.md) (its "UNBUILT" status line is out of date; the suite has since been compiled and merged, see CHANGELOG).

---

## How it plays

1. Press `~` to open the Unreal console and type `da help`. It lists only the commands your role may run. `da help <command>` explains one (usage, help, minimum role and aliases).
2. In the editor (PIE) and in single-player you are a **Developer** automatically (non-Shipping builds only). The host of a listen server is **Owner**.
3. Type a command, for example `da tp target`, `da weather storm 0.8 3h`, `da spawn wolf 5`. The result comes back in the console, in the log, on screen for 6 s (non-Shipping) and in the F10 panel's log.
4. Staff press **F10** to open the admin panel on the right of the screen. Every button is a command line sent the same way, so the server checks roles exactly as for the console; hover a button to see its command. Ordinary players pressing F10 get nothing.
5. On a dedicated server's own console, `da ...` runs directly with **Owner** rights (there is no caller, so commands that need a player refuse: "needs a player; it cannot run from the server console").

Arguments:

- Words are split on spaces; double quotes group words (`da give iron_ingot 5 "Old Tom"`); an unclosed quote runs to the end of the line (`FDAAdminArgs::Parse`).
- Player names match exactly first (any case), then by a unique part of the name. Offline players are named `id:<net id>` (from `da players`, `da bans` or the audit log) where a command allows it.
- Coin (`DAAdmin::ParseCoins`): a lone number is pence; otherwise parts like `5s` or `"3l 4s 2d"` (l or pound, s or shilling, d or p for pence; 12d = 1s, 20s = 1l). Junk, negatives or more than the purse cap are refused.
- World-time lengths (`ParseDuration`): `90m`, `6h`, `2d`, a plain number of hours, or parts with spaces (`"1d 6h"`).
- Time of day (`ParseHour`): `18`, `6.5` or `18:30`, with 0 <= hour < 24.
- Ban and mute lengths: `30m`, `2h`, `7d` or `perm`.
- Names for bookmarks, test states and files (`SanitizeName`): letters, digits, `-` and `_` only, at most 48 characters.
- `target` (or `t`) means the actor you are looking at, traced up to `TargetTraceDistance` (50000 cm); `me` or `self` (or nothing) means you.

---

## Rules and numbers

### Roles

`EDAAdminRole` ([DAAdminTypes.h](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Public/DAAdminTypes.h)), lowest to highest; each role can do everything below it.

| Role | Typed as | Meant for |
|---|---|---|
| `None` (Player) | `none`, `0` | Ordinary player: only commands whose minimum role is None (`help`, `whoami`) |
| `Moderator` | `mod`, `moderator`, `1` | See players, teleport to them, bring, kick, ban, mute, read-only views |
| `GameMaster` | `gm`, `2` | Live-game helper: teleport anywhere, fly, ghost, heal, take coin or items, inspect, bookmarks |
| `Developer` | `dev`, `3` | Builds and tests the game: every command, including the developer cheats in non-Shipping builds |
| `Owner` | `owner`, `4` | Server owner; can hand out any role, including Developer |

How the server decides a role (`UDAAdminSubsystem::ResolveRole`):

1. A role set in game with `da role` (session role, also saved for players with a platform ID) wins, and can demote as well as promote.
2. Otherwise the highest standing grant in Project Settings > DarkAge Admin > **Grants** whose `PlayerId` matches the player's unique net ID.
3. Non-Shipping builds only: Developer in PIE (`bDeveloperInPIE`), Developer in a standalone session (`bDeveloperInStandalone`), Owner for the local host of a listen server (`bOwnerForListenHost`), and at least `DefaultRoleInDevelopment` for everyone else (default None).
4. In Shipping builds only Grants and saved roles give a role.

Staff can act only on players with a lower role than their own (Owner can act on anyone), and `da role` can only give roles below your own. `da ban` and `da mute` cannot target yourself or anyone at or above your role.

### Permission check and replies

`FDAAdminRegistry::Execute` parses the line, finds the command by name or alias (case-insensitive), applies the designer rules and checks the role:

| Situation | Reply |
|---|---|
| Empty line | `Type "da help" for the list of commands.` |
| No such command | `Unknown command "x". Type "da help".` |
| Command exists but the caller is below Moderator and not allowed | The same `Unknown command` reply, so ordinary players cannot probe which commands exist |
| Switched off by a Command Rule | `"x" is switched off in Project Settings > DarkAge Admin.` |
| Staff below the minimum role | `"x" needs <role> or higher (you are <role>).` |
| Needs a player but came from the server console | `"x" needs a player; it cannot run from the server console.` |
| Sending too fast | `Too many commands; wait a moment.` |

### Limits

| Limit | Value | Where |
|---|---|---|
| Commands per player per second | 10 (`MaxCommandsPerSecond`, token bucket; extra commands are refused, not queued) | `UDAAdminComponent::ConsumeCommandToken` |
| Longest command line | 512 characters (`MaxLineLength`; longer lines are cut) | `DAAdminComponent.cpp` |
| Read-only view reply | 120 lines, then "(more lines cut)" (`DAAdminExtraViews::MaxReplyLines`) | `DAAdminExtraViews.h` |
| `da speed` | up to 20 (`MaxSpeedMultiplier`) | Settings |
| `da timescale` | up to 3600 world seconds per real second (`MaxTimeRatio`) | Settings |
| `da spawn` / `da npc` count | up to 30 (`MaxSpawnCount`) | Settings |
| `da killall` / `da despawn <radius>` default radius | 30 m (`DefaultClearRadiusMetres`) | Settings |
| `da place` props per map | 1000 (`MaxProps`) | Settings |
| `da prefab` scale | 0.1 to 10 | Usage text |
| `da guildskip` | at most 30 days | Help text |
| `da growtown` | up to 100 days | Help text |
| `da setattr` value | -1000000 to 1000000 | `DAAdminExtraRules.cpp` |
| `da weather` hold without a length | 6 world hours (`DefaultWeatherHours`) | Settings |
| `da tpf` without a distance | 1000 cm (`DefaultForwardTeleport`) | Settings |
| Fly speed before `da speed` | 1800 cm/s (`FlySpeed`) | Settings |

### Shipping builds

`DAAdmin.Build.cs` defines `DA_WITH_DEV_CHEATS=1` for every configuration except Shipping, where it is 0. Every command marked "Dev builds only" below is inside `#if DA_WITH_DEV_CHEATS` and does not exist in a Shipping build at all, whatever the Command Rules say. Moderation and game-master commands stay in Shipping, locked behind server-side roles. The automatic PIE, standalone and listen-host roles are also compiled out (`#if !UE_BUILD_SHIPPING`).

---

## Every admin command

81 commands are registered on master (counted from every `Register({...})` call). "Needs a player" means the command must be typed by a player (not the server console). "Dev builds only" means compiled out of Shipping.

### Info and players

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da help` | `?`, `commands` | `[command]` | Player (everyone) |  |  | Lists the commands you can use, or explains one. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da whoami` |  |  | Player (everyone) |  |  | Shows your name, role and player ID (the ID goes in Project Settings > DarkAge Admin > Grants). | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da where` | `loc`, `pos` | `[player]` | Moderator |  |  | Prints a location you can paste back into "da tp". | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da players` | `who` |  | Moderator |  |  | Lists everyone online with role, ID and location (the output also shows ping). | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da goto` |  | `<player>` | Moderator | yes |  | Teleports you next to a player. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da bring` | `summon` | `<player>` | Moderator | yes |  | Teleports a player in front of you. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da kick` |  | `<player> [reason]` | Moderator |  |  | Disconnects a player with an optional reason. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da role` | `setrole` | `<player> <none\|mod\|gm\|dev\|owner>` | Developer |  |  | Gives a player a role, saved across restarts (none removes it). You can only give roles below your own. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |

### Movement and vitals

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da tp` | `teleport` | `<x> <y> <z> \| <player> \| target` | Game Master | yes |  | Teleports you to a location, to a player, or to the spot you are looking at. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da tpf` | `forward` | `[distance cm]` | Game Master | yes |  | Teleports you forward along where you are looking. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da fly` |  |  | Game Master | yes |  | Fly with collision. Space rises, Left Ctrl sinks (keys in settings). | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da ghost` | `noclip` |  | Game Master | yes |  | Fly through walls and terrain. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da walk` |  |  | Game Master | yes |  | Back to normal walking with collision. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da speed` |  | `<multiplier>` | Game Master | yes |  | Multiplies your walk and fly speed (1 = normal). | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da heal` |  | `[me\|target\|player]` | Game Master |  |  | Fills health, shield, stamina and mana. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da god` |  | `[on\|off] [player]` | Developer |  | yes | Takes no damage. Toggles when on/off is left out. Developer builds only. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da kill` | `slay` | `[target\|me\|player]` | Developer |  | yes | Kills what you look at (default), yourself or a player. Developer builds only. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da setattr` |  | `<attribute> <value> [player]` | Developer |  | yes | Sets a player's attribute base value (Health, Stamina, MaxHealth...). Developer builds only. | [DAAdminExtraRules.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraRules.cpp) |

### Items, coin and economy

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da takecoin` |  | `<amount> [player]` | Game Master |  |  | Removes coin from a purse (refunds, exploit clean-up). | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da coin` | `givecoin`, `money` | `<amount> [player]` | Developer |  | yes | Adds coin to a purse. Developer builds only. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da give` | `item` | `<item id> [count] [player]` | Developer |  | yes | Puts items in a bag. Developer builds only. | [DAAdminBuiltins.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuiltins.cpp) |
| `da take` | `takeitem` | `<item id> [count] [player]` | Game Master |  |  | Removes items from a bag (refunds, exploit clean-up). | [DAAdminExtraViews.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraViews.cpp) |
| `da items` | `itemids` | `[filter]` | Moderator |  |  | Read-only: item IDs in the catalog, optionally only those containing the filter. | [DAAdminExtraViews.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraViews.cpp) |
| `da economy` | `econ` | `[history\|flush]` | Moderator |  |  | Economy dashboard: live coin supply, faucets, sinks, wages, and hourly snapshots. | [DAAdminExtraViews.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraViews.cpp) |

### Moderation (saved)

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da ban` |  | `<player\|id:netid> <30m\|2h\|7d\|perm> [reason]` | Moderator |  |  | Bans a player (kicks them if online). Saved across restarts. Offline players by id:<net id>. | [DAAdminModeration.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminModeration.cpp) |
| `da unban` |  | `<name\|netid>` | Moderator |  |  | Lifts a ban by the banned name or net ID. | [DAAdminModeration.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminModeration.cpp) |
| `da bans` |  |  | Moderator |  |  | Lists bans that have not run out. | [DAAdminModeration.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminModeration.cpp) |
| `da mute` |  | `<player\|id:netid> <30m\|2h\|7d\|perm> [reason]` | Moderator |  |  | Mutes a player. Saved across restarts; chat will check it once chat exists. | [DAAdminModeration.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminModeration.cpp) |
| `da unmute` |  | `<name\|netid>` | Moderator |  |  | Lifts a mute by name or net ID. | [DAAdminModeration.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminModeration.cpp) |
| `da mutes` |  |  | Moderator |  |  | Lists mutes that have not run out. | [DAAdminModeration.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminModeration.cpp) |
| `da roles` |  |  | Developer |  |  | Lists roles given in game with da role (saved across restarts). | [DAAdminModeration.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminModeration.cpp) |

### World, time and weather

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da clock` | `date` |  | Moderator |  |  | Shows the day, season, time of day and time speed. | [DAAdminWorldCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminWorldCommands.cpp) |
| `da time` | `settime` | `<hour \| hh:mm>` | Developer |  |  | Moves the clock forward to a time of day (18, 6.5, 21:30): sun, moon and NPC work hours together. | [DAAdminWorldCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminWorldCommands.cpp) |
| `da weather` | `wx` | `[state] [intensity 0-1] [length] [region]` | Developer |  |  | Lists region weather, or sets it: clear, overcast, rain, storm, fog, snow. No region = everywhere. | [DAAdminWorldCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminWorldCommands.cpp) |
| `da sim` | `npcs` |  | Moderator |  |  | NPC simulation status: running, living and total NPCs, simulated time, time speed. | [DAAdminWorldCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminWorldCommands.cpp) |
| `da skip` | `advance` | `<length>` | Developer |  | yes | Skips world time forward (30m, 6h, 2d, 1d 6h): date, season, moon and weather jump. NPCs are not fast-forwarded. Developer builds only. | [DAAdminWorldCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminWorldCommands.cpp) |
| `da timescale` | `timespeed` | `<ratio \| pause \| reset>` | Developer |  | yes | World seconds per real second for everything (sky date, NPCs, spoilage). 0 or pause stops the world. Developer builds only. | [DAAdminWorldCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminWorldCommands.cpp) |

### Spawning, NPCs, factions and quests

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da enemies` | `animals` | `[filter]` | Developer |  |  | Lists the enemy and animal IDs "da spawn" knows (built-in presets; DAEnemy assets with other IDs also work). | [DAAdminSpawnCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminSpawnCommands.cpp) |
| `da spawn` | `summonenemy` | `<enemy id> [count]` | Developer | yes |  | Spawns enemies or animals where you are looking (Enemy_Wolf, Animal_Deer, ...). "da enemies" lists IDs. | [DAAdminSpawnCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminSpawnCommands.cpp) |
| `da despawn` | `remove` | `[target \| <radius m> \| spawned]` | Developer |  |  | Removes enemies and animals without loot: the one you look at, all within a radius, or everything admins spawned. | [DAAdminSpawnCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminSpawnCommands.cpp) |
| `da killall` |  | `[radius m]` | Developer | yes | yes | Kills every enemy and animal around you; they die normally and drop loot. Developer builds only. | [DAAdminSpawnCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminSpawnCommands.cpp) |
| `da npc` | `addnpc` | `<faction> <role> [count] [region] \| <archetype id> [count] [region]` | Developer |  |  | Adds living NPCs to the simulation with their home where you look. Roles: Carpenter Smith Tanner Cook Soldier Labourer. | [DAAdminSpawnCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminSpawnCommands.cpp) |
| `da npckill` | `killnpc` | `<npc id>` | Developer |  | yes | Kills a simulated NPC by ID, for good. Developer builds only. | [DAAdminExtraViews.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraViews.cpp) |
| `da factions` |  |  | Moderator |  |  | Lists faction IDs. | [DAAdminSpawnCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminSpawnCommands.cpp) |
| `da standing` | `rep` | `[faction] [value \| +n \| -n] [player]` | Developer |  |  | Shows a player's faction standing (no limit either way), or sets or changes it. | [DAAdminSpawnCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminSpawnCommands.cpp) |
| `da quests` | `board` | `[region \| refresh]` | Moderator |  |  | Lists quest boards per region, one region's offers, or refills every board now. | [DAAdminSpawnCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminSpawnCommands.cpp) |
| `da quest` |  | `<accept \| abandon> <quest id> [player]` | Developer |  |  | Gives a player a quest from a board, or drops one they hold (the giver gets the reward back). | [DAAdminSpawnCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminSpawnCommands.cpp) |

### Inspect and read-only views

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da inspect` | `info`, `look` | `[target \| me \| <player> \| npc <id>]` | Game Master |  |  | Read-only sheet: NPC record (needs, action, coin, bag, family), enemy state, or player stats, bag, coin and standing. | [DAAdminInspect.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminInspect.cpp) |
| `da npcset` | `setnpc` | `<target \| id> <food \| rest \| safety \| coin> <value>` | Developer |  |  | Changes a living NPC's need (0-1) or coin, to test how it reacts. | [DAAdminInspect.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminInspect.cpp) |
| `da zone` | `zoneinfo` | `[player]` | Moderator |  |  | Read-only: the zone tier and death-drop rules where a player (default you) stands. | [DAAdminExtraViews.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraViews.cpp) |
| `da market` | `markets` | `[region] [item id]` | Moderator |  |  | Read-only: market regions, one region's listings, or one item's order book. | [DAAdminExtraViews.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraViews.cpp) |
| `da guilds` | `territories` |  | Moderator |  |  | Read-only: guilds, territories and sieges, with the guild clock. | [DAAdminExtraViews.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraViews.cpp) |

### Rules: infamy, zones, guilds and sieges

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da infamy` |  | `[value] [player]` | Developer |  | yes | Shows your infamy, or sets a player's infamy (0 clears it). Developer builds only. | [DAAdminExtraRules.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraRules.cpp) |
| `da zonetier` |  | `[safe \| partial \| full \| off]` | Developer |  | yes | Makes every death on the server use one zone tier, or turns that off. Developer builds only. | [DAAdminExtraRules.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraRules.cpp) |
| `da guildclock` |  |  | Moderator |  |  | Shows the guild clock and every open siege with its ID. | [DAAdminExtraRules.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraRules.cpp) |
| `da guildcoins` |  | `<guild tag> <coin>` | Developer |  | yes | Adds coin to a guild's treasury out of nothing, for playtests. Developer builds only. | [DAAdminExtraRules.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraRules.cpp) |
| `da siege` |  | `<start \| end> <siege id \| territory id>` | Developer |  | yes | Moves the guild clock to a siege's start or end so the territory rules run it. Developer builds only. | [DAAdminExtraRules.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraRules.cpp) |
| `da guildskip` |  | `<length>` | Developer |  | yes | Moves the guild clock forward (30m, 6h, 2d; at most 30d). Developer builds only. | [DAAdminExtraRules.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExtraRules.cpp) |

### Towns

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da towns` | `settlements` | `[filter]` | Moderator |  |  | Every settlement: how it is doing, people, idle hands, days of food, starving, fields and coin, as of now. | [DAAdminTownCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminTownCommands.cpp) |
| `da town` | `settlement` | `<region>` | Moderator |  |  | One settlement in full: people by trade, food, fields, goods, deaths, averages and its land. | [DAAdminTownCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminTownCommands.cpp) |
| `da refound` |  | `<region>` | Developer |  | yes | Settles an emptied town again with its founding people. Refused while anyone lives there. Developer builds only. | [DAAdminTownCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminTownCommands.cpp) |
| `da growtown` |  | `<region> <days> [thriving \| steady \| failing \| empty]` | Developer |  | yes | Runs up to 100 days of a town's building work at once, as if it were doing that well. Only its buildings change. Developer builds only. | [DAAdminTownCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminTownCommands.cpp) |

### Exploration

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da discoveries` | `places` |  | Game Master |  |  | Lists every place to discover, by collection, with who found it first. | [DAAdminExplorationCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExplorationCommands.cpp) |
| `da discover` |  | `<place\|all>` | Game Master | yes |  | Marks places found in your own journal. Gives no finds and takes no first finds. | [DAAdminExplorationCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExplorationCommands.cpp) |
| `da gotosite` |  | `<place>` | Game Master | yes |  | Takes you to a place to discover. | [DAAdminExplorationCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminExplorationCommands.cpp) |

### Build: bookmarks, test states, props and prefabs

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da mark` | `bookmark` | `<name> [note]` | Game Master | yes |  | Saves where you stand under a name, for this map, shared with all staff. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da marks` | `bookmarks` |  | Game Master |  |  | Lists this map's bookmarks. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da go` | `goto_mark` | `<bookmark>` | Game Master | yes |  | Teleports you to a bookmark. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da unmark` |  | `<bookmark>` | Game Master |  |  | Deletes a bookmark. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da state` | `teststate` | `<save \| load \| list \| delete> [name]` | Developer | yes | yes | Saves or restores a test setup: your position, bag, coin, time of day and weather. Load replaces your bag and coin. Developer builds only. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da place` | `prop` | `<cube\|sphere\|cylinder\|cone\|plane\|/mesh/path> [scale]` | Developer | yes |  | Places a block-out prop where you look, snapped to the grid, and selects it. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da select` |  | `[target \| none]` | Developer | yes |  | Selects the prop you look at for nudge/rot/scale/dup/del. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da nudge` | `move` | `<x> <y> <z> [cm, default grid steps]` | Developer | yes |  | Moves the selected prop. Plain numbers are grid steps; add "cm" as a fourth word for centimetres. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da rot` | `rotate` | `<yaw> [pitch] [roll]` | Developer | yes |  | Rotates the selected prop by these degrees (snapped to the rotation step). | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da scale` |  | `<factor>` | Developer | yes |  | Sets the selected prop's uniform scale. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da dup` | `duplicate` | `[x y z grid steps, default 1 0 0]` | Developer | yes |  | Copies the selected prop with an offset and selects the copy. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da del` | `delete` |  | Developer | yes |  | Deletes the selected prop. | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da props` |  | `<save \| load \| clear \| list \| undo>` | Developer |  |  | Saves this map's props to Saved/DAAdmin/<map>/Props.json, loads them back, removes them all, counts them, or removes the last placement (a prop, copy or prefab). | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da grid` |  |  | Developer |  |  | Shows the placement grid and rotation step (change them in Project Settings > DarkAge Admin > Building). | [DAAdminBuild.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminBuild.cpp) |
| `da prefab` |  | `<name \| list> [scale 0.1-10]` | Developer | yes |  | Places a grey-box wall, doorway, floor, pillar, stairs, ramp, room or tower where you look, facing you, as block-out props (props undo/save/clear cover it). | [DAAdminPrefabCommands.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminPrefabCommands.cpp) |

### Debug overlays

| Command | Aliases | Arguments | Min role | Needs a player | Dev builds only | What it does | Source |
|---|---|---|---|---|---|---|---|
| `da overlay` | `debug`, `ov` | `<npcs\|enemies\|players\|sim\|perf\|nav\|all\|off> [on\|off]` | Developer | yes | yes | Toggles debug overlays: labels over NPCs, enemies and players near you, HUD lines for the simulation and performance, the nav mesh. Developer builds only. | [DAAdminOverlays.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Private/DAAdminOverlays.cpp) |

### Notes on particular commands

- **`da weather [state] [intensity 0-1] [length] [region]`**: with no arguments it lists every region's weather. States: `clear`, `overcast`, `rain`, `storm`, `fog`, `snow`. Example `da weather storm 0.8 3h reach`. No region means everywhere. It holds for the length (default 6 world hours), then the seeded weather carries on. Server hooks: `ADAWorldEnvironment::AdminForceWeather`, `FDAWeatherTimeline::ForceCurrent`.
- **`da time`** moves the clock forward to a time of day; sun, moon and NPC work hours move together (`ADAWorldEnvironment::AdminSetSkyHour`).
- **`da skip <length>`** jumps date, season, moon and weather (`AdminAdvanceWorldTime`); NPCs are not fast-forwarded.
- **`da timescale <ratio | pause | reset>`** sets world seconds per real second for everything (sky date, NPCs, spoilage); `0` or `pause` stops the world (`AdminSetTimeRatio`, `UDANpcSimulationSubsystem::SetTimeRatio`).
- **`da spawn <id> [count]`**: enemy and animal IDs such as `Enemy_Wolf`, `Animal_Deer`; the prefix can be left off (`da spawn wolf 5`). `da enemies [filter]` lists the built-in presets; `DAEnemy` assets with other IDs also work. Admin-spawned actors are remembered so `da despawn spawned` can clear them.
- **`da despawn`** removes without loot; **`da killall`** kills normally so loot drops.
- **`da npc <faction> <role> [count] [region]`** or **`da npc <archetype id> [count] [region]`** adds living NPCs to the simulation with their home where you look. Roles: Carpenter, Smith, Tanner, Cook, Soldier, Labourer. The region comes from the nearest living NPC within `NpcRegionSearchRadius` (30000 cm) unless named.
- **`da standing [faction] [value | +n | -n] [player]`** shows or sets faction standing, which has no limit either way.
- **`da quest <accept | abandon> <quest id> [player]`** gives a quest from a board, or drops one (the giver gets the reward back).
- **`da god`** reuses the `State.Invulnerable` tag that dodge i-frames use, as a counted loose tag so the two don't clash. **`da kill`** goes through `UDAAttributeSet::ForceOutOfHealth`, so death and respawn run as for a real hit.
- **`da setattr <attribute> <value> [player]`** sets a base value on `UDAAttributeSet` (Health, Stamina, MaxHealth and so on; an unknown name lists the valid ones) and reports the value after effects and clamps.
- **`da zonetier [safe | partial | full | off]`** makes every death on the server use one zone tier, for testing death-drop rules anywhere.
- **`da siege <start | end> <siege id | territory id>`** moves the guild clock to a siege's start or end so the territory rules run it; `da guildclock` lists open sieges with IDs.
- **`da economy [history | flush]`** is the economy dashboard: current coin supply, faucets and sinks by source, wages paid and net flow (`UDAEconomySubsystem::CaptureSnapshot`); `history` shows the last 10 of up to 168 hourly snapshots (`MaxStoredSnapshots`); `flush` logs the current window, appends it to the history and resets it.
- **`da towns` / `da town <region>`** read settlement health (people, idle hands, days of food, starving, fields, coin; in full: people by trade, goods, deaths, averages, land). **`da refound <region>`** resettles an emptied town with its founding people (refused while anyone lives there). **`da growtown <region> <days> [thriving | steady | failing | empty]`** runs up to 100 days of a town's building work at once; only its buildings change.
- **`da discover <place | all>`** marks places found in your own journal only; it gives no finds and takes no first finds.

---

## The F10 admin panel

`UDAAdminUISubsystem` opens `UDAAdminPanel` for staff (`UDAAdminComponent::IsStaff()`, Moderator or above) when the panel key is pressed (F10 by default, Project Settings > DarkAge Admin > Panel Key). The panel is built entirely in C++ ([DAAdminPanel.cpp](https://github.com/Raio-Core/DA/blob/master/Source/DAAdminUI/Private/DAAdminPanel.cpp)), titled "Admin - <role>", with a **Close** button, six tabs, a command line ("Command, e.g. weather storm 0.8 2h", Enter runs it) and a log of results (`PanelLogLines` 80 lines, `PanelFontSize` 11).

Each button is a `UDAAdminCommandButton` holding a template: a `da` command line with optional `{player}`, `{item}`, `{count}` and `{name}` filled from the panel's fields (an empty player field means `me`), or a panel action starting with `#` (`#tab:N`, `#players`, `#select:Name`, `#enemies`, `#close`). It has no authority of its own: every template becomes a line sent through `UDAAdminComponent::RunCommand`.

| Tab | Sections and buttons (command run) |
|---|---|
| **Quick** | Me: Fly (`fly`), Ghost (`ghost`), Walk (`walk`), God (`god`), Heal (`heal`), Speed 1 / 3 / 10 (`speed N`), Teleport to aim (`tp target`), Forward 10 m (`tpf`), Where am I (`where`), Who am I (`whoami`). Around me: Inspect aimed (`inspect`), Inspect me (`inspect me`), Kill aimed (`kill`), Kill all 30 m (`killall`), Remove aimed (`despawn`), Remove all 40 m (`despawn 40`), Remove my spawns (`despawn spawned`). Info: Clock, Simulation, Players, Weather, Quest boards, My standing. Overlays: NPCs, Enemies, Players, Sim, Perf, Nav mesh, All (`overlay all on`), Off (`overlay off`). Custom: one button per entry in `CustomButtons`. |
| **Players** | "Player (empty = me)" field, Refresh list, the online list with Select / Go to / Bring / Heal per row. Selected player: Go to, Bring, Heal, God on, God off, Where, Standing, Inspect, Kick. Moderation (saved): Mute 1h, Unmute, Ban 1d, Ban 7d, Ban perm, Unban, Bans, Mutes, Saved roles. Role (saved): Player, Moderator, Game Master, Developer. |
| **World** | Time of day: Midnight 0, Dawn 6, Morning 9, Noon 12, Afternoon 15, Dusk 18, Night 21. Time speed: Pause, Normal, x10, x60, x600. Skip ahead: 1 hour, 6 hours, 1 day, 1 week. Weather everywhere: Clear, Overcast, Rain, Storm, Fog, Snow, List regions. Quests: Boards, Refill boards. |
| **Spawn** | Count and filter fields; every enemy and animal ID as a button (`spawn <id> {count}`). Items and coin (to the Players tab's player, or me): Item ID field and Give (`give {item} {count} {player}`); Coin: +1 shilling, +1 pound, +10 pounds, -1 pound (`takecoin 1l {player}`). |
| **Help** | Lists: All my commands (`help`), Enemy IDs, Factions. |
| **Build** | "Name (bookmark or test state)" field. Bookmarks: Save here, Go, Delete, List. Test states: Save, Load, Delete, List. Place block-out props: Cube, Big cube (`place cube 4`), Sphere, Cylinder, Cone, Plane (`place plane 4`), Select aimed, Grid. Edit selected prop: X+, X-, Y+, Y-, Up, Down (`nudge` by one grid step), Turn +15 / -15, Scale 1 / 2, Duplicate, Delete. All props on this map: Save, Load, Remove all, Count. |

### Disconnect notice

`UDAAdminDisconnectNotice` (a client `UGameInstanceSubsystem`) keeps the reason a server sent when it removes a player on purpose (a ban, a kick, a refused login arrives as `ENetworkFailure::FailureReceived` with the server's message) and shows it in a message box once the client has loaded its own map again; on its own Unreal only shows "connection lost". On the server side, `UDAAdminSubsystem::RemovePlayer` sends the message before kicking. A banned player trying to join is refused at pre-login with "You are banned from this server (<until>). Reason: <reason or none given>".

---

## Debug overlays

`da overlay <npcs | enemies | players | sim | perf | nav | all | off> [on | off]` (Developer, dev builds only; the layer name alone toggles it). Layers are bits in `EDAAdminOverlay`; `all` is NPCs, Enemies, Players, Sim and Perf (not Nav).

Every `OverlayInterval` (0.5 s) the server gathers, for each staff member with overlays on, the closest `MaxOverlayLabels` (60) labels within `OverlayRadius` (6000 cm) and sends them to that person alone (`UDAAdminComponent::ClientOverlayData`, unreliable). The client draws them with `UDebugDrawService`. `DAAdminOverlayLayout::Place` keeps labels from piling up in a crowd: nearest first, a later label that would cover one is lifted above it, and dropped if it would rise too far.

| Layer | Shows |
|---|---|
| `npcs` | Over each simulated NPC body: name and ID, faction, current action, food / rest / safety, coin ("NPC #id (no record)" when the body has no record) |
| `enemies` | Enemy or animal ID, health percent, brain state (idle, chasing, attacking, returning) |
| `players` | Name, role, health |
| `sim` (HUD) | "Sim: N alive / N, D days simulated, xR, step S s" and "World: day D, sky H h, world H h, time xR" |
| `perf` (HUD) | "Server: X ms frame, N actors, N connections", plus client fps and ping |
| `nav` | Toggles the nav mesh view on your own client (needs nav data on the client, as in PIE or a listen server) |

---

## Inspect

`da inspect [target | me | <player> | npc <id>]` (Game Master) prints a read-only sheet:

- **NPC body**: ID, name, title, sex, rank, faction, archetype and role, home region and location, current action and recipe with seconds left, food / rest / safety percentages, starving time, coin, bag (slots used, items) and family.
- **Enemy**: definition ID, class, health percent, brain state, location.
- **Player**: name, role, ID, health / shield / stamina / mana, location, god / move mode / speed, coin, bag, faction standing.
- **Anything else**: class, location, owner.

`da npcset <target | id> <food | rest | safety | coin> <value>` (Developer) changes a living NPC's need (0 to 1) or coin to test reactions.

---

## Building blocks, bookmarks and test states

Files live on the server under `Saved/DAAdmin/<map>/` (bookmarks, props) and `Saved/DAAdmin/TestStates/<name>.json`.

- **Bookmarks** (Game Master): `da mark <name> [note]`, `da marks`, `da go <name>`, `da unmark <name>`. Per map, shared by all staff.
- **Test states** (Developer, dev builds only): `da state save <name>` stores your position, bag, coin, sky hour and weather; `da state load <name>` puts them all back (bag and coin are replaced through the save system's restore path; position is skipped on a different map); `da state list`, `da state delete <name>`.
- **Block-out props** (Developer): `da place <cube | sphere | cylinder | cone | plane | /mesh/path> [scale]` places a prop where you aim, snapped to the 50 cm grid (`PlaceGridCm`) and sitting on the surface, and selects it. `da select`, `da nudge x y z [cm]` (grid steps by default), `da rot <yaw> [pitch] [roll]` (snapped to 15 degrees, `RotationSnapDegrees`), `da scale <f>`, `da dup [x y z]` (default 1 0 0 grid steps), `da del`. `da props save | load | clear | list | undo` keeps a map's props in `Saved/DAAdmin/<map>/Props.json`; `undo` removes the last placement (a prop, copy or prefab). Only props placed this way can be selected; level geometry is never moved.
- **Prefabs** (Developer): `da prefab <name | list> [scale]` places a grey-box `wall`, `doorway`, `floor`, `pillar`, `stairs`, `ramp`, `room` or `tower` where you look, facing you, built from engine basic shapes (100 cm across at scale 1) as ordinary block-out props, so `props undo | save | clear` cover them ([DAAdminPrefabs.h](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Public/DAAdminPrefabs.h)).
- `PropAliases` maps short names to meshes: `cube`, `sphere`, `cylinder`, `cone`, `plane` to `/Engine/BasicShapes/...`. Any static mesh path also works.

---

## Moderation (saved)

Bans, mutes and roles given with `da role` are saved by the server in `Saved/DAAdmin/Moderation.json`, so they survive restarts. Online players are named by name; anyone (online or offline) by `id:<net id>`. Durations: `30m`, `2h`, `7d`, or `perm`.

| Command | Does |
|---|---|
| `da ban <player \| id:netid> <length \| perm> [reason]` | Ban; kicks them now if online (with the reason), refuses them at login until it runs out |
| `da unban <name \| netid>` / `da bans` | Lift a ban / list bans that have not run out |
| `da mute <player \| id:netid> <length \| perm> [reason]` | Mute (saved); see Known gaps |
| `da unmute <name \| netid>` / `da mutes` | Lift a mute / list mutes |
| `da role <player> <none \| mod \| gm \| dev \| owner>` | Give a role now and save it for players with a platform ID (`none` removes the saved grant) |
| `da roles` | Roles given with `da role` (Settings `Grants` are separate and not listed) |

Player IDs come from the engine's online subsystem (`FUniqueNetIdWrapper::ToString` of the player state's unique net ID). With the `NULL` online service an ID belongs to a machine or session, not a person.

### Audit log

Every staff command goes to the log (`LogDAAdmin`) and, with `bWriteAuditLog` on, to `Saved/Logs/DAAdminAudit.log` on the server, one line per command:

```
<UTC ISO-8601 time> | <player name> | <player ID> | <role> | <command line> | ok/refused | <result message>
```

Refused attempts by ordinary players are not logged unless `bAuditPlayerAttempts` is on.

---

## How it works

| Class | Module | Role |
|---|---|---|
| `UDAAdminSubsystem` | DAAdmin | Server side, one per game world. Adds a `UDAAdminComponent` to every player controller at login (`HandlePostLogin`), refuses banned players at pre-login, resolves roles, runs commands through `FDAAdminRegistry`, writes the audit log, pushes overlays on a timer, tracks admin-spawned actors and selected props, stores moderation. On a client world it exists but does nothing. |
| `UDAAdminComponent` | DAAdmin | On every player controller: the one pipe from client to server (`RunCommand` sends `ServerRunCommand`, reliable). Holds and replicates the caller's role, god mode, move mode (Walk, Fly, Ghost), speed multiplier and overlay flags, re-applies them to each new pawn, and draws overlays on the owner's screen. |
| `FDAAdminRegistry` | DAAdmin | All commands and the permission check (`Find`, `GetAll`, `ResolveMinRole`, `IsAllowed`, `Execute`). Never touches the world, so permissions are unit-tested. |
| `FDAAdminCommand` | DAAdmin | `Name`, `Aliases`, `Usage`, `Help`, `Category`, `DefaultMinRole` (default Developer), `bNeedsCaller`, `Handler`. |
| `FDAAdminContext` | DAAdmin | What a handler gets: `World`, `Caller` (null from the server console), `CallerAdmin`, `Role` (Owner for the server console), `Args`, `Line`. |
| `FDAAdminArgs`, `FDAAdminResult` | DAAdmin | Parsed words with `Get`, `Rest`, `GetInt`, `GetFloat`, `GetBool` (on/off, true/false, 1/0, yes/no); `Ok` / `Fail` with a message. |
| `DAAdminConsole` | DAAdmin | Registers the `da` console command (`FAutoConsoleCommandWithWorldArgsAndOutputDevice`). On a client it sends the line through the local player's admin component ("da: not ready yet (still joining the server?)" before it exists); on a dedicated server it runs directly. An empty `da` runs `help`. |
| `UDAAdminSettings` | DAAdmin | Project Settings > Game > DarkAge Admin. |
| `UDAAdminUISubsystem`, `UDAAdminPanel`, `UDAAdminCommandButton` | DAAdminUI | The F10 panel. |
| `UDAAdminDisconnectNotice` | DAAdminUI | Shows the server's reason after a kick or ban. |

Commands are registered by file: `DAAdminBuiltins.cpp` (info, players, movement, vitals, items), `DAAdminWorldCommands.cpp`, `DAAdminModeration.cpp`, `DAAdminSpawnCommands.cpp`, `DAAdminInspect.cpp`, `DAAdminExtraViews.cpp`, `DAAdminExtraRules.cpp`, `DAAdminTownCommands.cpp`, `DAAdminExplorationCommands.cpp`, `DAAdminBuild.cpp`, `DAAdminPrefabCommands.cpp`, `DAAdminOverlays.cpp`. Other modules can add their own with `FDAAdminRegistry::Get().Register({...})` in their module startup.

```mermaid
sequenceDiagram
    participant U as Staff (client)
    participant C as UDAAdminComponent (client)
    participant SC as UDAAdminComponent (server)
    participant SS as UDAAdminSubsystem (server)
    participant R as FDAAdminRegistry
    U->>C: "da tp target" (console or F10 button)
    C->>SC: ServerRunCommand(line, max 512 chars)
    SC->>SC: token bucket (10 per second)
    SC->>SS: RunCommand(caller, line)
    SS->>SS: ResolveRole(caller)
    SS->>R: Execute(line, context, CommandRules)
    R-->>SS: FDAAdminResult (ok/refused, message)
    SS->>SS: WriteAudit
    SS-->>SC: result
    SC-->>C: ClientCommandResult
    C-->>U: console, log, on-screen text, panel log
```

---

## Server authority and replication

- **Server decides everything.** The client sends only the typed line. The server looks up the caller's role, checks the command, runs it and sends back the result. A client editing its own ini gains nothing: only the server reads the role settings.
- `UDAAdminComponent` replicates `Role`, `bGodMode`, `MoveMode`, `SpeedMultiplier` and `OverlayFlags` (owner reads them for display and so movement prediction agrees). `ServerRunCommand` is reliable; `ClientCommandResult` is reliable; `ClientOverlayData` is unreliable.
- Fly and ghost are server-authoritative; the owning client mirrors the move mode so prediction agrees. Space rises and Left Ctrl sinks (`FlyUpKey`, `FlyDownKey`).
- Overlay data goes only to the staff member who asked.
- `DAAdmin` is in every target (`DAServer.Target.cs` included); `DAAdminUI` is `ClientOnly` and must not be in the server target.

---

## Data assets, settings and content

### Project Settings > Game > DarkAge Admin (`UDAAdminSettings`)

Saved to `Config/DefaultGame.ini` ([DAAdminSettings.h](https://github.com/Raio-Core/DA/blob/master/Source/DAAdmin/Public/DAAdminSettings.h)).

| Category | Setting | Default | Meaning |
|---|---|---|---|
| Roles | `Grants` | empty | Standing grants: `PlayerId` (from `da whoami`), `Note` (free text), `Role` (default Moderator) |
| Roles / Development | `bDeveloperInPIE` | true | Everyone in PIE is Developer (never in packaged builds) |
| Roles / Development | `bDeveloperInStandalone` | true | Single-player is Developer (ignored in Shipping) |
| Roles / Development | `bOwnerForListenHost` | true | Listen-server host is Owner (ignored in Shipping) |
| Roles / Development | `DefaultRoleInDevelopment` | None | Role for everyone else in non-Shipping builds |
| Commands | `CommandRules` | empty | Per command: `Command` (main name, not alias), `MinRole` (replaces the default), `bDisabled` |
| Commands | `MaxCommandsPerSecond` | 10 | 1 to 50 |
| Commands | `TargetTraceDistance` | 50000 cm | How far `tp target` and `kill` look |
| Commands | `DefaultForwardTeleport` | 1000 cm | `tpf` with no distance |
| Commands | `MaxSpeedMultiplier` | 20 | |
| World | `DefaultWeatherHours` | 6 | |
| World | `MaxTimeRatio` | 3600 | |
| Spawning | `MaxSpawnCount` | 30 | |
| Spawning | `DefaultClearRadiusMetres` | 30 m | |
| Spawning | `NpcRegionSearchRadius` | 30000 cm | |
| Overlays | `OverlayRadius` | 6000 cm | |
| Overlays | `OverlayInterval` | 0.5 s | |
| Overlays | `MaxOverlayLabels` | 60 | |
| Building | `PlaceGridCm` | 50 cm | 0 = no snapping |
| Building | `RotationSnapDegrees` | 15 | 0 = free |
| Building | `PropAliases` | cube, sphere, cylinder, cone, plane | |
| Building | `MaxProps` | 1000 | |
| Fly | `FlySpeed` | 1800 cm/s | |
| Fly | `FlyUpKey` / `FlyDownKey` | Space Bar / Left Control | |
| Panel | `PanelKey` | F10 | |
| Panel | `PanelLogLines` | 80 | |
| Panel | `PanelFontSize` | 11 | |
| Panel | `CustomButtons` | empty | Label to command after `da`, for example `Sunrise` = `time 6` |
| Feedback | `bShowResultsOnScreen` | true | Non-Shipping only |
| Feedback | `OnScreenSeconds` | 6 s | |
| Audit | `bWriteAuditLog` | true | |
| Audit | `bAuditPlayerAttempts` | false | |

`Config/DefaultGame.ini` carries commented examples:

```ini
[/Script/DAAdmin.DAAdminSettings]
; Standing roles for packaged/server builds: type "da whoami" to get your ID, then add a line like
; +Grants=(PlayerId="<your id>",Note="<note>",Role=Owner)
; Per-command overrides: +CommandRules=(Command="kick",MinRole=GameMaster,bDisabled=False)
```

---

## Saving

| File (on the server) | What |
|---|---|
| `Saved/DAAdmin/Moderation.json` | Bans, mutes, saved roles |
| `Saved/DAAdmin/<map>/` | Bookmarks and `Props.json` |
| `Saved/DAAdmin/TestStates/<name>.json` | Test states |
| `Saved/Logs/DAAdminAudit.log` | Audit log |

Admin state on the component (god mode, move mode, speed, overlays) is not saved.

---

## Console and admin commands outside `da`

Other modules register plain console commands and variables. Most are server-side helpers for development (`ECVF_Cheat` where marked in code); they are not role-checked like `da` commands.

| Command or variable | Type | Arguments | Does | Source |
|---|---|---|---|---|
| `da.Audio.Debug` | CVar (int, cheat) | 0 / 1 | Ambience and music state on screen | DAAudioSubsystem.cpp |
| `da.DnDRolls` | CVar (int) | 0 / 1, default 1 | D20 randomness rolls throughout DarkAge (also Settings > Interface) | DADiceSubsystem.cpp |
| `da.Mood.Force` | CVar (float) | -1 or 0 to 1 | Hold the night blend at a value for tuning; -1 follows the world clock | DAMoodDirector.cpp |
| `da.Debug.LogMovement` | CVar (bool) | | Log each player character's location and net role once a second | DAPlayerCharacter.cpp |
| `da.Debug.AutoWalk` | CVar (float) | seconds | Locally controlled characters walk forward this long once, 2 s after possession (headless net tests) | DAPlayerCharacter.cpp |
| `da.Debug.AutoEngage` | CVar (int) | count | The local player is moved in front of the nearest other player 4 s after spawn, then attacks this many times, once a second | DAPlayerCharacter.cpp |
| `DADebugWalk [seconds]` | Exec on `ADAPlayerCharacter` | default 2 | Walk forward with normal predicted input (no-op in Shipping) | DAPlayerCharacter.h |
| `DADebugAttack` | Exec | | Press the light melee input once | DAPlayerCharacter.h |
| `DADebugDodge` | Exec | | Press the dodge input once | DAPlayerCharacter.h |
| `da.Character.Create` | Command | `<Name> <Homeland> <Female\|Male> [Height=100] [Slot=Option ...]` (use `_` for a space) | Character creation from the console | DACharacterComponent.cpp |
| `da.Character.Options` | Command | | Lists homelands and look options | DACharacterComponent.cpp |
| `da.Character.Preview` | Command | `<Female\|Male> [Height=100] [Slot=Option ...]` | Changes only your own screen | DACharacterBodyComponent.cpp |
| `DA.Sim.Dump` | Command (cheat) | | Logs every simulated NPC: needs, action, inventory | DANpcSimulationSubsystem.cpp |
| `DA.Sim.AddNpc` | Command (cheat) | `<ArchetypeAssetName> [Count]` | Adds NPCs to the server simulation | DANpcSimulationSubsystem.cpp |
| `DA.Sim.Kill` | Command (cheat) | `<NpcId> [KillerPlayerId]` | Kills a simulated NPC permanently, seen by neighbours | DANpcSimulationSubsystem.cpp |
| `DA.Sim.Memories` | Command (cheat) | `<NpcId>` | Logs an NPC's family and memories | DANpcSimulationSubsystem.cpp |
| `DA.Sim.Beliefs` | Command (cheat) | `<Region> <PlayerId>` | What a region's NPCs believe a player did | DANpcSimulationSubsystem.cpp |
| `DA.Sim.Gossip` | Command (cheat) | | Runs one gossip tick now and logs it | DANpcSimulationSubsystem.cpp |
| `DA.Chronicle.Dump` | Command (cheat) | | Logs recent Living Chronicle entries | DAChronicleSubsystem.cpp |
| `DA.Guild.Dump` | Command | | Logs every guild, territory and siege | DAGuildSubsystem.cpp |
| `DA.Guild.GrantTreasury` | Command (dev) | `<TAG> <Coins>` | Adds coins to a guild treasury out of nothing | DAGuildSubsystem.cpp |
| `DA.Guild.AdvanceClock` | Command (dev) | `<Seconds>` | Moves the guild clock forward | DAGuildSubsystem.cpp |
| `DA.Season.Dump` | Command | | Logs the season calendar, clock and active PvP rule | DASeasonSubsystem.cpp |
| `DA.Season.Force` | Command (dev) | `<SeasonId\|Preset>` | Forces a season or a built-in rule (BloodMoon, Truce, WardensWatch, Plunder, IronSkin, HuntingSeason, Neutral) until `DA.Season.Clear` | DASeasonSubsystem.cpp |
| `DA.Season.Clear` | Command (dev) | | Hands the season back to the calendar | DASeasonSubsystem.cpp |
| `DA.Season.AdvanceClock` | Command (dev) | `<Seconds>` (negative goes back) | Moves the season clock | DASeasonSubsystem.cpp |
| `DA.Party.Dump` | Command | | Logs every party (* leads) | DAPartySubsystem.cpp |
| `DA.Party.Invite` | Command (dev) | `<InviterName> <TargetName>` | Sends an invite as if the inviter asked (all rules apply) | DAPartySubsystem.cpp |
| `DA.Battle.Muster` | Command | `<AttackerFaction> <DefenderFaction>` | Fields both war parties now (server only) | DABattleSubsystem.cpp |
| `DA.Dungeon.Show` | Command | `[seed]` | Builds a barrow above the first player and puts them in it | DADungeon.cpp |
| `DA.Building.ShowStates` | Command | | Builds one house in every state in front of the first player (real, saved structures) | DAStructureSubsystem.cpp |
| `DA.Building.TestCastle` | Command | `[pieces=3000] [progress=1]` | Builds a castle and logs how long it took (real, saved) | DAStructureSubsystem.cpp |
| `DA.Building.Measure` | Command | | Logs pieces, boxes and mesh copies built on this machine and the time taken | DAStructureSubsystem.cpp |
| `DA.Building.ClearDebug` | Command | | Removes every structure made by ShowStates and TestCastle | DAStructureSubsystem.cpp |

### Server monitor GUI

`scripts/server-gui.ps1` is a Windows Forms "DarkAge (DA) Dedicated Server Monitor" (map list, port box defaulting to 7777, Start 24/7, Stop, Join Local Client, Open Logs) that polls every 2 s for an `UnrealEditor-Cmd` or `DAServer` process and its UDP port, shows PID, RAM and uptime, and tails the newest `Saved/Logs/Server_*.log`. See [Dedicated Server and Hosting](Dedicated-Server-and-Hosting).

---

## Tests

Filter `DA.Admin` (15 tests in `Source/DAAdmin/Private/Tests`, 1 in `Source/DAAdminUI/Private/Tests`).

| Test | Covers |
|---|---|
| `DA.Admin.Parse.Words` | Quote grouping, `Rest`, `GetBool` |
| `DA.Admin.Parse.Coins` | `ParseCoins` (pence, l/s/d parts, junk, overflow) |
| `DA.Admin.Parse.TimeAndDuration` | `ParseHour`, `ParseDuration` |
| `DA.Admin.Roles.Parse` | `ParseRole` words and numbers |
| `DA.Admin.Roles.Permission` | `IsAllowed`, `ResolveMinRole` with Command Rules, unknown-command replies |
| `DA.Admin.Roles.NeedsCaller` | Commands that need a player refuse from the server console |
| `DA.Admin.Build.SnapAndNames` | `SnapToGrid`, `SnapAngle`, `SanitizeName` |
| `DA.Admin.Prefabs.Layouts`, `DA.Admin.Prefabs.Placement` | Prefab piece layouts and placement maths |
| `DA.Admin.ExtraRules.FormatSeconds`, `.SiegeTargets`, `.TierWords` | Rule-command helpers |
| `DA.Admin.ExtraViews.FilterAndRows`, `.ReplyCapAndCounts` | Filters, row packing, the 120-line cap, counts |
| `DA.Admin.OverlayLabelsDoNotOverlap` | `DAAdminOverlayLayout::Place` |
| `DA.Admin.Disconnect.ShowsTheServersReason` | `UDAAdminDisconnectNotice::ReasonToShow` |

---

## Known gaps and open work

- **Mutes do not reach chat.** `da mute` saves the mute and `UDAAdminSubsystem::IsMuted` answers for it, but nothing in chat calls it. Chat has its own `UDAChatSubsystem::MutePlayer` / `IsPlayerMuted` (in `DAGameplay`), which nothing in the admin suite calls. The command's help text still says "chat will check it once chat exists".
- Moderation is one JSON file per game server; the TDD plans to move it to a backend database once one is chosen.
- Later items listed in the TDD: AI paths, settlement and region bounds and per-class actor counts in overlays; NPC memories and relationship edges and the player quest list in the inspect sheet; a gizmo-style mouse drag and exporting props to a level; force-completing a quest (needs a referee hook in DAQuests).
- Player IDs come from the `NULL` online service, so a grant or ban follows a machine or session, not a person, until an account service exists.
- The `da players` help text says "role, ID and location", but the command also prints each player's ping.

---

## Related pages

- [Home](Home)
- [UI, HUD and Minimap](UI-HUD-and-Minimap)
- [Audio](Audio)
- [Dedicated Server and Hosting](Dedicated-Server-and-Hosting)
- [Build and Test Guide](Build-and-Test-Guide)
- [Architecture and Modules](Architecture-and-Modules)
- [NPC Simulation](NPC-Simulation)
- [Living Towns](Living-Towns)
- [Guild Territory and Sieges](Guild-Territory-and-Sieges)
- [Regional Markets and Coin](Regional-Markets-and-Coin)
- [Infamy and Bounties](Infamy-and-Bounties)
- [Zone Risk Tiers and Death Loot](Zone-Risk-Tiers-and-Death-Loot)
- [World Time and Weather](World-Time-and-Weather)
- [Enemies Bosses and Spawns](Enemies-Bosses-and-Spawns)
- [Exploration and Discoveries](Exploration-and-Discoveries)
- [Parties and Chat](Parties-and-Chat)
- [Networking and Server Authority](Networking-and-Server-Authority)
