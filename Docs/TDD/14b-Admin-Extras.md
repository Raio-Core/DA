# 14b - Admin extras: debug views, world controls, panel and building (DAAdmin)

Status: unbuilt. Stacked on the core admin suite (14 - Admin and Debug, PR 45). Uses its registry, roles,
console (`da <command>`), audit log and `UDAAdminComponent::RunCommand`; changes none of its rules.

## What ships and what does not

The core suite keeps moderation in release builds and compiles developer cheats out (`DA_WITH_DEV_CHEATS`).
The extras follow the same line:

| Kind | Commands | Role | Release builds |
|---|---|---|---|
| Read-only views | stats, zone, npc, npcs, market, guilds, sim, items | Moderator | ship |
| Moderation | take (items, like takecoin) | Game master | ships |
| World, rules, economy | setattr, infamy, zonetier, guildcoins, siege, guildclock, time, simpause, simratio, simstep, npcadd, npckill | Developer | compiled out |
| Grey-box building | block, prefab, blocks, grid | Developer | compiled out |

The rules for every command live in one table (`DAAdminExtrasSpecs.cpp`); `DA.Admin.Extras.Rules` fails if a
command that changes the world ships, if any extra opens to ordinary players, or if an extra takes over a core name.

## Commands

- `da stats [player]`: attributes (current and base), tags, coin, bag, infamy, zone, guild, admin state.
- `da zone [player]`: zone tier and drop rules where they stand.
- `da npc <id>`, `da npcs [radius m]`: NPC needs, action, coin, inventory, family and memories.
- `da market [region] [item]`: regions, listings, or one item's order book.
- `da guilds`: guilds, territories, sieges and their clocks.
- `da sim`: NPC simulation clock and counts, world time and sky.
- `da items [filter]`: item IDs in the catalog.
- `da take <item> [count] [player]`.
- Dev only: `setattr`, `infamy`, `zonetier <safe|partial|full|off>`, `guildcoins`, `siege <start|end> <id>` (moves the guild
  clock so the territory rules run it), `guildclock`, `time <hour>`, `simpause`, `simratio`, `simstep <minutes>`, `npcadd`, `npckill`.
- Dev only building: `block [shape] [scale | sx sy sz]`, `prefab <wall|doorway|floor|pillar|stairs|ramp|room|tower|...>`,
  `blocks <undo|clear|count>`, `grid <cm> [yaw step]`. Blocks are replicated `ADAAdminBlock` actors, never saved, capped by
  Project Settings > DarkAge Admin Tools > Max Blocks. A `UDAAdminPrefabSet` data asset adds or replaces prefabs.

## Panel

Console `DA.AdminPanel` opens `UDAAdminPanel`: quick buttons, a command box and the replies. Built in C++ with
`Style` properties; a Blueprint subclass set as `PanelClass` in DarkAge Admin Tools can restyle it. It only calls
`RunCommand`, so it grants nothing the console does not.

## Dev hooks in other modules (`#if !UE_BUILD_SHIPPING`)

`UDAInfamySubsystem::DevSetInfamy`, `UDAZoneRiskSubsystem::DevSetTierOverride/DevGetTierOverride`,
`UDANpcSimulationSubsystem::DevSetPaused/DevSetTimeRatio/DevRunSimSeconds` (tick body moved into `RunSteps`),
`ADAWorldEnvironment::DevSetHour`. `UDAItemCatalogSubsystem::GetItemIds` is a plain, always-on list.
