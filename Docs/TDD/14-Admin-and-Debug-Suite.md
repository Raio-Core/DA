# 14 - Admin and Debug Suite (DAAdmin)

Status: unbuilt (written without an Unreal compiler; plain-C++ parts checked with a stand-in build).

## What it is

A development-only module that gives playtesters and the developer an in-game way to run the server:
admin commands that run on the server behind a role check, read-only debug views, an admin panel, and
grey-box building helpers. **None of it exists in Shipping**: `DAAdmin.Build.cs` sets `WITH_DA_ADMIN=0` for
Shipping, so the subsystem is never created, no component is added, no console command is registered and the
server RPC refuses.

## How a command runs

1. The player types `DA.Admin give Iron_Ore 5` (or `DA.Admin.Give Iron_Ore 5`, or clicks a panel button).
2. The client sends the **text only** through `UDAAdminComponent::ServerRunCommand` (on the player controller,
   replicated to the owner only).
3. `UDAAdminSubsystem::RunCommand` (server) rate-limits the player, works out their role from the server's own
   settings (`FDAAdminPermissions::ResolveRole`), and hands the line to `FDAAdminCommandRegistry::Dispatch`.
4. Dispatch tokenizes the line strictly, finds the command, **checks the role before anything else**, checks the
   argument count, and only then calls the handler.
5. The handler validates its arguments against server data (item catalog, players, subsystems) and changes state
   through the same server APIs gameplay uses (`UDAInventoryComponent::AddItem`, `UDAWalletComponent`, ...).
6. Every command that changes the game, and every refused command, is written to the audit log
   (`audit` command, and `LogDAAdmin` in the server log).

Nothing the client sends describes an item, an amount it may have or a role. Admin item creation is the one
deliberate exception to "never trust client input that creates items": it is gated by a server-decided role,
validated against the catalog and audited.

## Roles

`None < Observer < Moderator < GameMaster < Developer`. Sources (highest wins):

| Source | Applies to |
|---|---|
| `Grants` in DarkAge Admin settings | unique net IDs (stable IDs only; a `Session:<n>` ID never matches) |
| `-DAAdminIds=a,b` server command line | Developer |
| `bGrantLocalHost` | the player on the machine running the game (standalone, listen host) |
| `bGrantEveryoneInEditor` | every player in a PIE session |
| `grant <player> <role>` | session only; game master or above, never on yourself, never above your own role, only on players below you |

`-DANoAdmin` or `bEnabled=False` turns every role into None. `RoleOverrides` can move a command's role, but a
command that changes the game never drops below Moderator.

## Commands

Run `DA.Admin help` in game for the list your role can use. Groups:

- General: help, whoami, players, watch, audit, grant
- Movement: tp, tpaim (server-side trace), bring, fly, noclip, walk, speed
- Vitals: god (invulnerable tag, lasts through respawn), heal, kill (normal death path), setattr
- Items and coin: give, take, items, coins
- Rules: infamy, zonetier (server-wide override), zone
- Guilds: guilds, guildcoins, siege start|end (moves the guild clock), guildclock
- Time and simulation: time, simpause, simratio, simstep, sim
- NPCs: npc (needs, inventory, family, memories), npcs, npcadd, npckill
- Markets and stats: market, stats (GAS attributes, tags, coin, infamy, zone, guild)
- Building: block, prefab (wall, doorway, floor, pillar, stairs, ramp, room, tower, or a `UDAAdminPrefabSet`), blocks undo|clear|count, grid

`watch <view>` repeats a read-only view every second (on screen, or in the panel when it is open).

## Panel

`DA.Admin.Panel` opens `UDAAdminPanel`: quick buttons, a command line and the replies. It is built in C++ and
styled through its `Style` properties; set `PanelClass` in settings to a Blueprint subclass to restyle it or add
buttons.

## Dev hooks added to other modules (all `#if !UE_BUILD_SHIPPING`)

- `UDAInfamySubsystem::DevSetInfamy`
- `UDAZoneRiskSubsystem::DevSetTierOverride` / `DevGetTierOverride` (checked in `GetZoneAt`)
- `UDANpcSimulationSubsystem::DevSetPaused`, `DevSetTimeRatio`, `DevRunSimSeconds` (its tick body moved into `RunSteps`)
- `ADAWorldEnvironment::DevSetHour`
- `UDAItemCatalogSubsystem::GetItemIds` (not dev-only; a plain list of IDs)

## Tests

`DA.Admin.Permissions.*` (role resolution, grants, overrides, and that dispatch refuses before any handler runs
for every role pair) and `DA.Admin.CommandLine.*` (tokenizer, number parsing, toggles, rate limit, audit ring
buffer, reply limits, grid snapping, built-in prefab layouts).
