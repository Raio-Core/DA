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
- Regional markets in `DAGameplay`: coin purses (`FDACoinPurse`, `UDAWalletComponent`), per-region order books (`FDARegionalMarket`) with escrow, price/time matching, partial fills, cancels and claims, a `DAMarketRegion` data asset for per-region fees and tax, `UDAMarketSubsystem` on the server, `UDAMarketComponent` for player requests, `ADAMarketRegionVolume`, and automation tests under `DA.Gameplay.Market`
- Server persistence in `DAGameplay`: player bags and coin, and every region's market (orders, escrow, claims) saved in atomic, versioned checkpoints with migrations, crash recovery and a conservation check on load (`UDAPersistenceSubsystem`, `FDAPersistenceCore`, `FDAFileSaveStore`), and automation tests under `DA.Gameplay.Persistence`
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