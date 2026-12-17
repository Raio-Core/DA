# Changelog

All notable changes to this project will be documented in this file.

The format is based on [Keep a Changelog](https://keepachangelog.com/en/1.0.0/),
and this project adheres to [Semantic Versioning](https://semver.org/spec/v2.0.0.html).

## [Unreleased]

### Added
- Item and recipe foundation in `DAGameplay`: `UDAItemDefinition` and `UDARecipeDefinition` primary data assets, registered with the Asset Manager
- `FDAInventory`, an actor-free inventory struct shared by players and the server NPC simulation, with all-or-nothing add, remove, move/split/merge/swap, exchange and craft
- `UDAInventoryComponent` on `ADAPlayerState`: server-only changes, owner-only fast-array replication, validated client request RPCs and timed crafting
- `UDAItemCatalogSubsystem` for ID lookups, and automation tests under `DA.Gameplay.Inventory`
- Equipment with three Tether slots: actor-free `FDAEquipment` rules, `UDAEquipmentComponent` on `ADAPlayerState` (server-only changes, gear stats as Infinite gameplay effects, owner-only contents plus visible-gear IDs for others), tunable `UDAEquipmentLayoutAsset`, and tests under `DA.Gameplay.Equipment`. Tether gear grants stats only when it stands in for an empty regular slot; lowering a max vital clamps the current value (tests under `DA.Gameplay.Vitals`)
- Zone risk tiers and death loot: `ADAZoneRiskVolume` and `UDAZoneRiskProfile` data assets, `UDAZoneRiskSubsystem` tier lookup and server-only death drops (Safe nothing, Partial a seeded share, Full everything but Tether), server-owned `ADALootContainer` with validated loot RPCs, a player death event for infamy, and tests under `DA.Gameplay.ZoneRisk`
- Infamy and bounties: server-only infamy for killing meaningfully weaker players (scaled by power gap, zone tier and a seasonal PvP rule data asset), online-time decay, a self-defence rule (no infamy for killing someone who started the fight), automatic bounties at tier thresholds, player-funded bounties with escrow, claim rules against self, funder, alt/guildmate, repeat-kill and cooldown abuse, coins through an `IDABountyCoinBank` interface, a replicated nameplate tier on `ADAPlayerState`, a gear-score power rating, and tests under `DA.Gameplay.Infamy`
- Guild territory and sieges: server-only guilds with ranks, invites, join cooldown and a treasury (`FDAGuildRoster`), coins through an `IDAGuildCoinBank` interface, territory claims and daily upkeep tied to zone tiers, weekly UTC siege windows, siege declaration with notice and escrow, objective capture with hold-all-to-win (`FDATerritoryMap`), `UDAGuildSubsystem`, `UDAGuildComponent` on `ADAPlayerState`, placed `ADATerritoryVolume` and `ADASiegeObjective` actors, sanctioned-war kills that give no infamy, and tests under `DA.Gameplay.Guild` and `DA.Gameplay.Territory`
- Comprehensive README.md with architecture diagrams, setup guides, and contributing guidelines
- CONTRIBUTING.md with detailed development workflow and coding standards
- GitHub Actions CI/CD pipeline (`.github/workflows/ci.yml`)
- MIT License
- Code quality checks (clang-format, include-what-you-use)
- Automated documentation generation with Doxygen
- README auto-update workflow for contributor stats

### Changed
- Fixed Enhanced Input subsystem usage in `DAPlayerCharacter.cpp`
- Corrected movement axis mapping (X=strafe, Y=forward/back)
- Added `Super::SetupPlayerInputComponent()` call
- Added `EnhancedInputSubsystems.h` include

### Fixed
- Compilation error: `AddMappingContext` not a member of `UEnhancedInputComponent`
- Compilation error: `DefaultMappingContexts` undeclared identifier
- Movement direction inversion (D key moved forward, A key moved backward)

## [0.1.0] - 2026-10-10

### Added
- Initial project structure with DA and DACharacters modules
- DACharacterBase base class with jump functionality
- DAPlayerCharacter with dual camera system (First/Third person)
- Enhanced Input integration with mapping contexts
- Four gameplay variants scaffolded:
  - Third Person
  - Combat
  - Platforming
  - Side Scrolling
- Input actions: Move, Look, Jump, ToggleCameraPerspective
- Default Input Mapping Context (IMC_Default)
- Project configuration files (DefaultEngine.ini, DefaultGame.ini, etc.)
- Basic level prototyping assets
- Character mannequin assets (Manny/Quinn)
- .gitignore for Unreal Engine projects

### Technical Details
- Unreal Engine 5.8
- C++20 standard
- Visual Studio 2022 17.8+ toolchain
- Windows 10 SDK 10.0.22621
- Enhanced Input plugin
- StateTree & GameplayStateTree plugins
- Modular plugin architecture

---

## Release Template

### [X.Y.Z] - YYYY-MM-DD

#### Added
- Feature descriptions

#### Changed
- Changes to existing functionality

#### Deprecated
- Soon-to-be removed features

#### Removed
- Removed features

#### Fixed
- Bug fixes

#### Security
- Vulnerability fixes