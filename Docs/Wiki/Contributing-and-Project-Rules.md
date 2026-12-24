# Contributing and Project Rules

DarkAge is an MMO built in a public repository by a very small team with AI help, so a few rules carry a lot of weight: the server decides everything, NPCs and players use the same item data, purchased art never goes into git, and every change arrives on its own branch with a clear account of what changed and how it was checked. This page collects those rules, the Git LFS and `.gitignore` setup that enforces the asset rules, the commit and pull request conventions, and the code style actually used in `Source/`. Where the older [CONTRIBUTING.md](https://github.com/Raio-Core/DA/blob/master/CONTRIBUTING.md) and the code disagree, this page says which one master follows.

---

## The core rules

### 1. Gameplay logic is server-authoritative C++; Blueprints are for tuning only

- Every rule that decides an outcome (damage, loot, coin, items, skills, infamy, markets, guilds, NPC simulation) runs on the server, in C++.
- Blueprints and data assets may change **numbers and looks** (tuning values, meshes, sounds, widget styling through a Blueprint subclass), never the rules. For example the UI's `UDAUIRoot::PanelClasses`, `UDAUIPartyFrame` and `UDAUIChatBox` take a Blueprint subclass only to restyle; the C++ still decides.
- Tunables live in C++ settings classes (`UDeveloperSettings`, shown under Project Settings > Game > DarkAge ...) and in data assets and JSON, so designers retune without code changes.
- Background: [ADR-004 (GAS)](https://github.com/Raio-Core/DA/blob/master/Docs/ADR/004-GAS.md) and [ADR-008 (network model)](https://github.com/Raio-Core/DA/blob/master/Docs/ADR/008-NetworkModel.md).

### 2. NPCs and players share item definitions and recipe data assets

- There is one item catalogue and one set of recipes. A simulated NPC smith and a player smith use the same `UDAItemDefinition` and `UDARecipeDefinition` assets (primary asset types `DAItem` and `DARecipe` in `Config/DefaultGame.ini`).
- The asset name is the stable ID. **Do not rename shipped items or recipes**; add `PrimaryAssetIdRedirects` instead (the comment in `DefaultGame.ini` says so).
- Every preset recipe needs a crafting station and exactly one crafting skill, or tests fail (see [Build and Test Guide](Build-and-Test-Guide)).

### 3. The server simulation reads inventories without spawning actors

- The NPC simulation (`DASimulation`) keeps thousands of NPCs as plain records with actor-free inventories (`FDAInventory`). It must be able to read and change them without spawning a body. Bodies (`ADASimulationNpc`) appear only near players and only mirror the record.
- Write new systems the same way: a plain struct or class with pure functions holding the rules (testable without a world), and a thin component or actor on top for replication and the world.

### 4. Never trust client input that creates or moves items

- Clients send **requests with IDs and counts**, never a balance, a price, an item stack or a position they computed. Examples: `UDAInventoryComponent::RequestMoveItem`, `UDAMarketComponent::RequestPlaceOrder`, `UDAInfamyComponent::RequestPostBounty`, `UDABankComponent::RequestDepositItem`.
- The server RPC behind each request checks ownership (component RPCs only run for the owning connection), rate limits, distance (measured by the server from the pawn), liveness and every game rule, then moves the items and coin itself.
- Client-side checks (a market draft, a slot choice) are advisory only. Client-side interaction (`IDAInteractable::OnInteractLocal`) may open a screen but anything that changes the world goes through `IDAServerInteractable` / `UDAInteractionComponent` or another validated request.
- Admin commands follow the same rule: the client sends only the typed line; the server checks the role (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)).

### 5. One branch per change, draft PRs, and a report

- Start each change on its own branch from the most up-to-date `master`. Branch names in the history use `feature/<short-description>`, `fix/<short-description>` and `antigravity/<short-description>` (work done with another tool).
- Open the pull request as a **draft** until it has been built and tested locally.
- Every PR description says **what changed** and **how it was verified** (which build, which test filters, what was tried in play, and what was not compiled or not tested). If a PR sits on another (stacked PRs), say which and the merge order.
- Code written away from an Unreal compiler is marked "(unbuilt)" in the CHANGELOG and commit messages until someone compiles it.

### 6. Ask before destructive steps

Ask the project owner first before:

- deleting files,
- rewriting git history (rebase of shared branches, amending pushed commits, filter-branch),
- force-pushing.

---

## Assets, Git LFS and purchased packs

### Git LFS

`.gitattributes` stores binary files in Git LFS:

| Pattern | Attributes |
|---|---|
| `*.uasset`, `*.umap` | `filter=lfs diff=lfs merge=lfs -text lockable` |
| `*.png`, `*.jpg`, `*.jpeg`, `*.gif`, `*.ico` | LFS |
| `*.ttf`, `*.otf`, `*.woff`, `*.woff2` | LFS |
| `*.zip`, `*.tar`, `*.gz`, `*.7z` | LFS |
| `*.exe`, `*.dll`, `*.so`, `*.dylib` | LFS |
| `*.fbx`, `*.blend`, `*.psd`, `*.tga`, `*.exr`, `*.hdr`, `*.wav`, `*.ogg`, `*.mp4` | LFS (source art) |
| `*.uproject`, `*.ini`, `*.Build.cs`, `*.Target.cs`, `*.h`, `*.cpp`, `*.cs`, `*.md`, `*.txt`, `*.yml`, `*.yaml`, `*.json`, `*.xml`, `*.py`, `*.ps1`, `*.bat`, `*.sh`, `*.svg`, Visual Studio and JetBrains files | `text` (line endings normalised; `* text=auto` covers the rest) |

`.uasset` and `.umap` are `lockable`, so two people cannot edit the same asset at once. CI's lint job fails if any `.uasset` or `.umap` is committed without LFS (see [CI and Automation](CI-and-Automation)).

### The 1 GB rule: purchased packs never go in git

GitHub's free LFS tier is 1 GB of storage and bandwidth, and the repository is **public**, so purchased (Fab, Marketplace) packs must never be committed: they are licensed, not redistributable, and large.

- Purchased packs live **only on each machine**. Copy them into `Content/` at the same relative path they had in the pack (`scripts/tools/migrate_assets.py` copies chosen assets with everything they reference).
- Unchanged packs either keep their own top-level folder under `Content/` (each one listed in `.gitignore`, below) or go under `Content/ThirdParty/<PackName>/` with the pack's licence file beside them (the place the UI and icon notes use). Note that `Content/ThirdParty/` is **not** in `.gitignore` on master, so never `git add` it; stage only the files you mean to commit.
- **Own content lives in `Content/DarkAge/`, by feature** (`Data`, `Maps`, `Materials/Horses`, `UI`, `World`, ...). Anything reworked from a pack moves into `Content/DarkAge/` with its licence file.
- **Commit only assets actually placed or used**, not whole packs or experiments.
- Code never hard-requires a pack: the item icons, sound library, creature looks and town dressing skip whatever is missing and log it, so a fresh clone still opens and runs.

On master, git holds only the project's own content: `Content/DarkAge/` (data JSON, two maps, horse coat materials, `DA_UITheme`, ground material and road mask), the template folders (`Characters`, `Input`, `LevelPrototyping`, `ThirdPerson`, `Variant_*`), the external actor and object folders of the levels, `_RC`, and two small textures under `Content/InventoryKit` used by the UI theme.

### `.gitignore` entries for local packs

Besides the usual Unreal (`Binaries/`, `Build/`, `DerivedDataCache/`, `Intermediate/`, `Saved/`), Visual Studio, Rider, VS Code, OS, compiled and packaged files (`*.pak`, `*.sig`, `*.ucas`, `*.utoc`), `.gitignore` lists every pack folder that lives only on the PC:

| Folder | What it is |
|---|---|
| `/Content/ROG_Modular_Assets/` | Purchased pack migrated into Content |
| `/Content/DarkAge/Audio/` | Sound and music packs (see [Audio](Audio)) |
| `/Content/City_Nature_Sounds/`, `/Content/Thunder_Sounds/`, `/Content/Interface_And_Item_Sounds/`, `/Content/DamageVocalizations_Male/`, `/Content/Audio/_Content/`, `/Content/Medieval_Environment/` | Sound packs and the medieval environment kit |
| `/Content/AnimalVarietyPack/` | Animal bodies |
| `/Content/YI_NPC/`, `/Content/SKnight_modular/`, `/Content/FlexibleCombatSystem/`, `/Content/Deaths/`, `/Content/DarkMedieval/`, `/Content/WeaponsPack02/`, `/Content/ResourcePack/`, `/Content/DragonCave/` | Enemy bodies, clips and weapons |
| `/Content/MCO_Mocap_Basics/` | Free mocap animation pack |
| `/Content/Dungeon_Modular_V1/` | Barrow dungeon kit |
| `/Content/EasyBuildingSystem/` | Tool work animations and tool props |
| `/Content/CraftResourcesIcons/` | Item and recipe icons |
| `/Content/Medieval_Kitchen_Accesories_01/` | Cook and market props |
| `/Content/AfricanAnimalsPack/` | Wild horse body and clips |

Generated files (`*.generated.h`, `*.generated.cpp`, `*.gen.cpp`), Python bytecode and `*.local` / `*.private` files are also ignored. `.uproject` and `.uplugin` files must be committed.

When you add a new pack on your machine, add its folder to `.gitignore` in the same change that first references it, with a one-line comment naming the pack and saying it lives only on each machine.

---

## Commits

### What CONTRIBUTING.md says

CONTRIBUTING.md asks for [Conventional Commits](https://www.conventionalcommits.org/):

```
<type>(<scope>): <subject>

<body>

<footer>
```

Types: `feat`, `fix`, `docs`, `style`, `refactor`, `perf`, `test`, `chore`, `build`, `ci`, `revert`. Scopes it lists: `core`, `chars`, `input`, `camera`, `combat`, `platform`, `sidescroll`, `anim`, `ai`, `build`, `docs`. Footers: `BREAKING CHANGE: ...`, `Closes #123`, `Fixes #456`, `Refs #789`, `Co-authored-by: ...`.

### What the history does

Recent commits on master are plain sentences in the imperative that say what the change does, for example "Give holds 2 farmers so hen pens survive spring in 1-year world test", "Add generated horse coat materials (M_HorseCoat, MI_HorseCoat_Dun/Bay/Grey)", or "Play tavern dice against real purses, and let players haggle, bandage and dowse by skill (unbuilt)". Merges come from pull requests ("Merge pull request #146 from ..."). Either style is accepted in practice; what matters is that the subject says what changed and the body or PR says how it was verified. Mark code that has not been compiled with "(unbuilt)".

### Pull requests

From CONTRIBUTING.md, adapted to how the repository works:

- Target `master` (CONTRIBUTING.md says `develop`, but this repository's checkout has only `master`, and PRs have been merged into `master`; CI runs on both names).
- Title says what changed; description gives the changes, the verification, linked issues, and the merge order if stacked.
- Checklist: builds in Development Editor, automated tests pass (`DA.` filter), manual testing done, no new warnings, docs updated (TDD page, CHANGELOG, wiki page in `Docs/Wiki`).
- CI must be green: Lint and the pre-build check always; the Unreal build when the self-hosted runner is on (see [CI and Automation](CI-and-Automation)).
- `.github/CODEOWNERS` requests review from the repository owners for everything, and from the build owner for `*.Build.cs`, `*.Target.cs`, `Config/` and `.github/dependabot.yml`.

---

## Code style (as used on master)

CONTRIBUTING.md's naming table asks for `m_` prefixes on member variables, camelCase locals and UPPER_SNAKE constants. **The code on master does not do this**; it follows the standard Unreal Engine style, and new code should match the code around it:

| Element | Convention on master | Example |
|---|---|---|
| UObject classes | `U` + PascalCase, module prefix `DA` | `UDAInventoryComponent` |
| Actors | `A` + PascalCase | `ADASimulationNpc` |
| Structs | `F` + PascalCase | `FDAInventory`, `FDASoundRule` |
| Enums | `E` + PascalCase, `enum class` | `EDAZoneRiskTier`, `EDAAdminRole` |
| Interfaces | `I` + PascalCase (with `U` interface class) | `IDAInteractable` |
| Members and locals | PascalCase, no `m_` | `SpeedMultiplier`, `ListingsOffset` |
| Booleans | `b` prefix | `bShowNpcNameplates` |
| Constants | `constexpr` PascalCase in a namespace | `BoardRefreshInterval`, `MaxReplyLines` |
| Object pointers in UPROPERTY | `TObjectPtr<>`, soft references for assets | `TObjectPtr<UDAUIHud>`, `TSoftObjectPtr<UDAUITheme>` |
| Console | `da` admin command; `da.Area.Name` or `DA.Area.Name` for console variables and commands | `da.Audio.Debug`, `DA.Sim.Dump` |
| Tests | `DA.<Area>.<Group>.<What>` | `DA.UI.Minimap.Zoom` |

Other conventions seen throughout `Source/`:

- **Every file starts with the project's copyright header line** (copy it from any existing file), and every header has `#pragma once` (CI checks the latter).
- **Plain-English doc comments** (`/** ... */`) on every public class, struct, function and setting, saying what it does and why, with units (`Units = "cm"`, `"s"`) and clamps (`ClampMin`) on settings.
- **Pure logic in namespaces or plain structs** (`DAUIMarketLogic`, `FDASoundscape`, `FDAAdminRegistry`) so it can be unit-tested without a world; components and actors stay thin.
- **Client to server** calls are named `Request*` (client-callable) backed by `Server*` RPCs; replies are `Client*` RPCs or replicated properties with `OnRep_*`.
- **Settings classes** are `UDeveloperSettings` with `Config = Game, DefaultConfig`, category `Game`, display name "DarkAge ..."; per-player choices use `Config = GameUserSettings`.
- **Module dependencies are commented** in each `*.Build.cs`, saying why each module is needed.
- **Avoid names that shadow** locals, parameters, members (including engine base members like `Slot`, `Owner`, `Brush`) or globals, and names that `windows.h` defines as macros (`FormatMessage`, `ReplaceFile`); keep test helpers in a named namespace (see [Build and Test Guide](Build-and-Test-Guide)).
- **Shipping-only differences** go behind defines: `DA_WITH_DEV_CHEATS` (admin cheats) and `!UE_BUILD_SHIPPING`.
- Blueprint asset prefixes from CONTRIBUTING.md: `BP_` Blueprints, `WBP_` widget Blueprints, `ABP_` animation Blueprints; data assets in the repo use `DA_` (`DA_UITheme`), materials `M_` and `MI_`.

Include order from CONTRIBUTING.md: the file's own header first, then engine includes, plugin includes, project includes, each alphabetical.

---

## Architecture decision records

[Docs/ADR](https://github.com/Raio-Core/DA/tree/master/Docs/ADR) holds the early decisions. Several predate the current module layout and are kept for history.

| ADR | Title | Status in its file |
|---|---|---|
| 001 | Use C++20 Standard | Accepted |
| 002 | Enhanced Input over Legacy Input | Accepted |
| 003 | StateTree over Behavior Trees | Accepted |
| 004 | Gameplay Ability System for Abilities | Accepted |
| 005 | Data-Driven Variant Configuration | Accepted |
| 006 | Three-Module Architecture (DA, DACharacters, DAEditor) | Accepted (superseded in practice: master has 13 modules, see [Architecture and Modules](Architecture-and-Modules)) |
| 007 | Async Asset Loading for Variants | Proposed |
| 008 | Client-Server with Prediction for Multiplayer (server-authoritative gameplay, client prediction, reconciliation, lag compensation; dedicated server preferred) | Proposed (the game is built this way) |
| 009 | Nanite for Static Geometry | Proposed |
| 010 | Automation Testing + Gauntlet for Gameplay | Proposed (automation tests are in daily use; Gauntlet is not) |

New ADRs use the template in the index: Status, Context, Decision, Consequences (positive, negative, neutral), Alternatives Considered.

---

## Documentation to update with a change

- The system's TDD page in `Docs/TDD/` (design and numbers).
- `CHANGELOG.md` (mark "(unbuilt)" until compiled).
- The matching wiki page in `Docs/Wiki/`; every push to master that changes `Docs/Wiki` publishes it to the GitHub wiki (see [CI and Automation](CI-and-Automation)).

---

## Getting set up

See [Build and Test Guide](Build-and-Test-Guide) for the one-time setup (UE 5.9, Visual Studio from `.vsconfig`, Git LFS), building `DAEditor` and running tests, and [Dedicated Server and Hosting](Dedicated-Server-and-Hosting) for servers.

---

## Related pages

- [Home](Home)
- [Build and Test Guide](Build-and-Test-Guide)
- [CI and Automation](CI-and-Automation)
- [Editor Scripts and Tools](Editor-Scripts-and-Tools)
- [Architecture and Modules](Architecture-and-Modules)
- [Networking and Server Authority](Networking-and-Server-Authority)
- [NPC Simulation](NPC-Simulation)
- [Items Recipes and Inventory](Items-Recipes-and-Inventory)
- [Gathering Crafting and Quality](Gathering-Crafting-and-Quality)
