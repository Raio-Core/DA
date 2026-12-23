# Build and Test Guide

How to build DarkAge and run its automation tests on Windows with PowerShell, and the build traps this project has actually hit. DarkAge is C++ first (13 game modules under `Source/`), and a lot of its code has been written away from an Unreal compiler, so the rule is simple: **build after every checkout, then run the `DA.` tests, before you play or merge anything.** A fast, engine-free pre-build check (`scripts/ci/precompile_check.py`) catches the most common MSVC-only errors in seconds; see [CI and Automation](CI-and-Automation).

Sources: [Docs/Compiling-on-Windows.md](https://github.com/Raio-Core/DA/blob/master/Docs/Compiling-on-Windows.md), [scripts/build-and-test.ps1](https://github.com/Raio-Core/DA/blob/master/scripts/build-and-test.ps1), [scripts/build-and-test.sh](https://github.com/Raio-Core/DA/blob/master/scripts/build-and-test.sh), [.github/workflows](https://github.com/Raio-Core/DA/tree/master/.github/workflows).

---

## Rules of thumb

1. **Put the `cd` line first in every PowerShell block.** Every command below assumes PowerShell is standing in the project folder (the one that holds `DA.uproject`). A block that starts with `cd "<your project folder>"` works no matter where the window was left.
2. **Build after every checkout, before testing.** Switching branch, pulling, or checking out a PR changes C++; the editor binaries on disk are then stale. Close the editor, build, then test.
3. **Use the test filter `DA.` with the dot.** `Automation RunTests DA.` runs only DarkAge's tests (every one is named `DA.<Area>.<...>`). Plain `DA` (no dot) is a substring match that also picks up engine tests whose names contain "DA", which takes far longer and can crash the run.
4. **Close the Unreal Editor before building.** A build while the editor is open is refused ("Unable to build while Live Coding is active").
5. **Keep the quote marks.** Engine and project paths often contain spaces.
6. **Regenerate project files when a change adds or removes source files or modules** (most PRs do).

Throughout this page, replace `<your engine folder>` with the folder where Unreal Engine 5.9 is installed (the one containing `Engine\`), and `<your project folder>` with the folder holding `DA.uproject`.

---

## One-time setup

1. **Unreal Engine 5.9** from the Epic Games Launcher (Unreal Engine > Library > add 5.9). `DA.uproject` has `"EngineAssociation": "5.9"`.
2. **Visual Studio with the C++ game tools.** In the Visual Studio Installer choose **More > Import configuration** and pick the project's `.vsconfig`. It selects the Unreal debugger and IDE components, MSVC 14.50 x86/x64 tools and ATL, Clang, the Windows 11 SDK 22621, the .NET 4.6.2 targeting pack, and the Core Editor, Managed Desktop, Native Desktop and Native Game workloads.
3. **Git and Git LFS**: install Git for Windows, then run `git lfs install` once. `.uasset` and `.umap` files are LFS pointers (see [Contributing and Project Rules](Contributing-and-Project-Rules)).
4. Optional: **GitHub CLI** (`gh`, then `gh auth login`) to check out pull requests by number.
5. Optional: **Python 3** with `pip install -r scripts/ci/requirements.txt` (tree-sitter 0.27.0 and tree-sitter-cpp 0.23.4) to run the pre-build check locally.

---

## Get the code

```powershell
cd "<your project folder>"
git fetch origin
git checkout master
git pull
```

To try a pull request:

```powershell
cd "<your project folder>"
gh pr checkout 123
```

or without the GitHub CLI, check out the branch named on the PR page:

```powershell
cd "<your project folder>"
git fetch origin
git checkout <branch-name>
```

Stacked PRs say in their description which PR they sit on and the order to merge; merge in that order.

---

## Generate project files

Needed the first time and whenever files or modules are added or removed.

- File Explorer: right-click `DA.uproject` > **Generate Visual Studio project files** (Windows 11: **Show more options** first).
- Command line:

```powershell
cd "<your project folder>"
& "<your engine folder>\Engine\Build\BatchFiles\GenerateProjectFiles.bat" "$PWD\DA.uproject"
```

This writes `DA.sln` next to `DA.uproject` (`*.sln` is git-ignored).

---

## Build the editor (`DAEditor`)

### Command line (Build.bat)

```powershell
cd "<your project folder>"
& "<your engine folder>\Engine\Build\BatchFiles\Build.bat" DAEditor Win64 Development "-Project=$PWD\DA.uproject" -WaitMutex -NoHotReload
```

| Argument | Meaning |
|---|---|
| `DAEditor` | Target from `Source/DAEditor.Target.cs` (Type Editor): every module, `DA` plus `DACharacters`, `DAGameplay`, `DASimulation`, `DAEncounters`, `DAQuests`, `DABuilding`, `DALivelihoods`, `DAExploration`, `DAAdmin`, `DAAdminUI`, `DAUI`, `DAAudio` |
| `Win64 Development` | Platform and configuration |
| `-Project=...DA.uproject` | Which project |
| `-WaitMutex` | Wait for another UBT run instead of failing |
| `-NoHotReload` | Do not try to hot-reload into a running editor (used by `build-and-test.ps1` and CI) |

It ends with `Result: Succeeded`, or errors with file names and line numbers.

### Other targets

| Target | File | Type | Modules | Builds with the launcher engine? |
|---|---|---|---|---|
| `DAEditor` | `DAEditor.Target.cs` | Editor | All 13 | Yes |
| `DA` | `DA.Target.cs` | Game | All 13 | Yes (CI builds it too) |
| `DAClient` | `DAClient.Target.cs` | Client | All 13 | No, needs a source-built engine |
| `DAServer` | `DAServer.Target.cs` | Server | 10 (no `DAAdminUI`, `DAUI`, `DAAudio`) | No, needs a source-built engine |

All targets use `BuildSettingsVersion.V8` and `EngineIncludeOrderVersion.Unreal5_9`. For server and client packaging see [Dedicated Server and Hosting](Dedicated-Server-and-Hosting).

### Visual Studio

Open `DA.sln`, set **Development Editor** and **Win64**, set **DA** (under Games) as the startup project, and **Build > Build Solution** (Ctrl+Shift+B). Errors appear in the Error List; the Output window has the full log.

---

## Run the automation tests

### By hand (UnrealEditor-Cmd)

Close the editor, build, then:

```powershell
cd "<your project folder>"
& "<your engine folder>\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\DA.uproject" -ExecCmds="Automation RunTests DA.;Quit" -unattended -nopause -nosplash -NullRHI -nosound -stdout -TestExit="Automation Test Queue Empty"
```

| Argument | Meaning |
|---|---|
| `-ExecCmds="Automation RunTests DA.;Quit"` | Run every test whose name starts `DA.` then quit |
| `-unattended -nopause -nosplash` | No dialogs, no pause at the end, no splash |
| `-NullRHI -nosound` | No GPU rendering or audio device (tests need neither) |
| `-stdout` | Log to the console |
| `-TestExit="Automation Test Queue Empty"` | Exit when the queue empties, with a non-zero exit code if a test failed |
| `-log` (optional) | Open a log window |

To run one area, swap the filter: `DA.Gameplay`, `DA.Simulation`, `DA.Encounters`, `DA.Quests`, `DA.Livelihoods`, `DA.UI`, `DA.Admin`, `DA.Audio`, `DA.Building`, `DA.Exploration`, `DA.Characters`. Several at once are joined with `+`, for example `DA.Encounters+DA.Livelihoods`. A deeper prefix narrows further (`DA.Gameplay.Infamy`, `DA.UI.Minimap`). The full log is in `<your project folder>\Saved\Logs\DA.log`; search it for `Test Completed` or `Error`.

In the editor: **Tools > Test Automation**, tick the tests under `DA`, press **Start Tests**.

### With the scripts

`scripts/build-and-test.ps1` builds `DAEditor` and runs the tests in one go, and exits with the failing exit code:

```powershell
cd "<your project folder>"
.\scripts\build-and-test.ps1 -EngineDir "<your engine folder>"
.\scripts\build-and-test.ps1 -EngineDir "<your engine folder>" -Filter "DA.UI"
.\scripts\build-and-test.ps1 -EngineDir "<your engine folder>" -SkipBuild
```

| Parameter | Default | Meaning |
|---|---|---|
| `-EngineDir` | the author's engine path; pass your engine folder | Engine root |
| `-Filter` | `DA.` | Test filter |
| `-SkipBuild` | off | Run the tests without building first |

It runs `Build.bat DAEditor Win64 Development -Project=<project> -WaitMutex -NoHotReload` (stops on a build failure), then the `UnrealEditor-Cmd.exe` line above. The project path is worked out from the script's own folder.

`scripts/build-and-test.sh` does the same on a Mac with `Build.sh DAEditor Mac Development` and `UnrealEditor-Cmd`. The engine folder comes from the environment variable `UE_ENGINE_DIR` (default the launcher's shared Mac install), and the first argument is the filter (default `DA.`):

```bash
cd "<your project folder>"
UE_ENGINE_DIR="<your engine folder>" ./scripts/build-and-test.sh "DA.UI"
```

### Play with a server and clients in the editor

Next to Play: **Play options > Net Mode > Play As Listen Server** (or **Play As Client** for a separate server), **Number of Players** 2. For a headless dedicated server and a smoke test, see [Dedicated Server and Hosting](Dedicated-Server-and-Hosting).

---

## Known build traps (real lessons from this project)

These broke real local builds of DarkAge. All but the last are also what `scripts/ci/precompile_check.py` looks for, so run it (or read its CI result) before spending a full Unreal build.

### 1. Variable shadowing is an error (C4456, C4457, C4458, C4459)

Unreal builds treat these MSVC shadowing warnings as errors:

| Code | Meaning | Example that broke a build |
|---|---|---|
| C4456 | A local hides another local in an outer scope | Two `Index` loops nested |
| C4457 | A local hides a function parameter | Parameter `Count` and a local `Count` |
| C4458 | A local or parameter hides a data member of its class, **including private members inherited from engine classes** | A widget function with a local named `Slot` (`UWidget::Slot`), an actor with `Owner` (`AActor::Owner`), a brush with `Brush` (`ABrush::Brush`) |
| C4459 | A local or parameter hides a namespace-scope (global) variable | A file-level `TestFlags` and a function parameter `TestFlags` |

**Unity builds make it worse.** UnrealBuildTool glues a module's `.cpp` files into a few large unity files. A file-scope `static` or anonymous-namespace variable, or a `using namespace` at file scope, in one test file is then visible in every later file of the same unity file. Two test files that each declare a file-scope helper with the same name (or one file's global and another file's local) collide even though each compiles on its own. Keep test helpers inside a **named** namespace per file (for example `namespace DABankTests { ... }`), give them unique names, and never put `using namespace` at file scope in a `.cpp`.

### 2. Windows macros collide with your names

`windows.h` defines many API names as macros (`FormatMessage` becomes `FormatMessageW`, `ReplaceFile` becomes `ReplaceFileW`), and Unreal does not undefine all of them. A DarkAge function or variable with one of those names is silently renamed in files that see `windows.h` and not in others, so it fails to compile or link. Choose another name: the save store's file swap is called `ReplaceFileAtomic` for this reason. `precompile_check.py` carries a list of 157 such names (`WINDOWS_MACROS`). Names Unreal undefines itself (`GetObject`, `SendMessage`, `DrawText`, `DeleteFile`) are safe.

### 3. Test flags must be visible at file (global) scope

`IMPLEMENT_SIMPLE_AUTOMATION_TEST(Class, "DA.Area.Name", Flags)` expands **outside any function**, at file scope. So the `Flags` argument must be something visible there:

```cpp
// Works: the flags spelled out
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDAAudioPresenceTest, "DA.Audio.Soundscape.Presence",
	EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter)

// Works: a constant in a named namespace, named in full
namespace DABankTests
{
	static constexpr EAutomationTestFlags TestFlags =
		EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter;
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FDABankTransferItemTest, "DA.Gameplay.Bank.TransferItemConservation", DABankTests::TestFlags)
```

What fails (C2065 or C2872): a bare `TestFlags` that is only declared inside a function or a namespace the macro cannot see; a name that is ambiguous because two namespaces provide it; or a name that only compiles because an **earlier file in the same unity build** declared it or pulled it in with `using namespace`, which breaks as soon as the unity split moves.

### 4. Every recipe needs a crafting station and a skill

Data, not syntax, but it fails the test run. Every preset recipe in `Source/DAGameplay/Private/Items/DAItemPresets.cpp` must:

- have a crafting station in `FDACraftingRules::GetPresetStation` (`Source/DAGameplay/Private/Crafting/DACraftingStation.cpp`), or be listed as hand-made in the station test; checked by `DA.Gameplay.Loop.Crafting.StationRules`;
- be trained by **exactly one** crafting skill in `Source/DAGameplay/Private/Skills/DASkillPresets.cpp`; checked by `DA.Gameplay.Skills.Wiring.EveryPresetRecipeHasASkill`.

`precompile_check.py` mirrors both checks (error code `DATA`).

### 5. Other things that go wrong

- **"Unable to build while Live Coding is active"**: close the editor and build again.
- **"Could not find a part of the path"** or a command splits at a space: a path lost its quote marks.
- **Missing module, or "could not be compiled. Try rebuilding from source manually"**: regenerate project files, then build with Build.bat to see the real error.
- **Errors in files a PR changed**: note file and line and send them back on the PR; code written without an Unreal compiler often needs a few small fixes on its first build.
- **"Server targets are not currently supported from this engine distribution"**: you tried to build `DAServer` or `DAClient` with the launcher engine (see [Dedicated Server and Hosting](Dedicated-Server-and-Hosting)).
- **A new module is missing on the server**: every `Runtime` module in `DA.uproject` must also be in `DAServer.Target.cs`; `ClientOnly` modules (`DAUI`, `DAAdminUI`, `DAAudio`) must not be.

---

## Automation tests on master

571 tests are registered with `IMPLEMENT_SIMPLE_AUTOMATION_TEST` (no `IMPLEMENT_COMPLEX_AUTOMATION_TEST` is used), counted on master. Grouped by the first two parts of their names (what you pass as a filter), with the third part:

| Prefix (filter) | Tests | Third-level groups (count) |
|---|---|---|
| `DA.Admin` | 16 | `Build` 1, `Disconnect` 1, `ExtraRules` 3, `ExtraViews` 2, `OverlayLabelsDoNotOverlap` 1, `Parse` 3, `Prefabs` 2, `Roles` 3 |
| `DA.Audio` | 7 | `Library` 1, `Music` 3, `Soundscape` 2, `Volumes` 1 |
| `DA.Building` | 15 | `Ledger` 6, `Parts` 2, `Persistence` 2, `Pieces` 4, `Shape` 1 |
| `DA.Characters` | 1 | `Movement` 1 |
| `DA.Encounters` | 36 | `Animals` 5, `Attacks` 1, `Boss` 1, `Brain` 1, `CombatWeight` 2, `Contribution` 1, `Dungeon` 8, `Loot` 1, `Lore` 8, `Presets` 1, `Shape` 1, `Wildlife` 6 |
| `DA.Exploration` | 6 | `Catalog` 1, `Find` 1, `Save` 1, `ShippedPlaces` 1, `Study` 1, `View` 1 |
| `DA.Gameplay` | 286 | `Animation` 3, `Bank` 3, `BountyListing` 2, `Character` 8, `Chat` 11, `Combat` 29, `Crafting` 3, `Dice` 2, `DndWorld` 5, `Economy` 2, `Equipment` 14, `Guild` 10, `Infamy` 40, `Inventory` 12, `ItemData` 2, `ItemIcons` 3, `ItemPresets` 1, `Items` 3, `Loop` 8, `Market` 11, `Party` 19, `Persistence` 22, `Season` 14, `Skills` 17, `Stamina` 9, `Territory` 8, `Vitals` 2, `Weapons` 4, `World` 6, `ZoneRisk` 13 |
| `DA.Livelihoods` | 41 | `Battles` 5, `Chronicle` 3, `Gathering` 3, `Guide` 2, `Hire` 3, `KillStanding` 1, `Perishables` 3, `Saving` 3, `Settlements` 1, `Shop` 9, `Towns` 8 |
| `DA.Quests` | 20 | `Dialogue` 3, `Generator` 5, `Hostiles` 2, `Logic` 1, `Premises` 1, `Saving` 4, `Subsystem` 1, `Work` 3 |
| `DA.Simulation` | 103 | `Chronicle` 3, `Clock` 2, `Death` 2, `Determinism` 1, `Family` 2, `Farming` 10, `Memory` 4, `Naming` 7, `Needs` 3, `NpcBody` 19, `Persistence` 3, `PlayerPersons` 1, `Rumour` 7, `Spawn` 1, `Trade` 11, `Work` 4, `World` 14, `WorldContent` 2, `WorldNames` 3, `WorldYear` 4 |
| `DA.UI` | 40 | `Accessibility` 1, `Character` 2, `Format` 2, `Guide` 2, `Hud` 4, `Journal` 2, `Loop` 4, `Map` 2, `Market` 6, `Minimap` 8, `Root` 1, `Settings` 4, `Shop` 2 |
| **Total** | **571** | |

By the source module that holds the test file (names do not always match the folder, for example some tests in `Source/DALivelihoods` are named `DA.Simulation.*`, and two party-frame tests in `Source/DAUI` are named `DA.Gameplay.Party.Frame.*`):

| Module folder | Tests |
|---|---|
| `DA` | 0 |
| `DAAdmin` | 15 |
| `DAAdminUI` | 1 |
| `DAAudio` | 7 |
| `DABuilding` | 15 |
| `DACharacters` | 1 |
| `DAEncounters` | 36 |
| `DAExploration` | 6 |
| `DAGameplay` | 284 |
| `DALivelihoods` | 55 |
| `DAQuests` | 20 |
| `DASimulation` | 89 |
| `DAUI` | 42 |

Test files live in each module's `Private/Tests/` folder and are wrapped in `#if WITH_DEV_AUTOMATION_TESTS`. Most use `EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::ProductFilter`; tests that need editor-only objects use `EAutomationTestFlags::EditorContext`. Most are pure logic tests that need no world, which is why the project keeps gameplay rules in plain structs and namespaces of pure functions.

### Writing a new test

1. Put it in `Source/<Module>/Private/Tests/<Area>Tests.cpp`, inside `#if WITH_DEV_AUTOMATION_TESTS`.
2. Name it `DA.<Area>.<Group>.<What>` so the `DA.` filter finds it.
3. Pass flags that are visible at file scope (trap 3), and keep helpers in a named namespace with names unique to the file (trap 1).
4. Run `python3 scripts/ci/precompile_check.py --only-module <Module>` before building.
5. Build `DAEditor`, run the area's filter, then `DA.` before you push.

---

## Related pages

- [CI and Automation](CI-and-Automation)
- [Dedicated Server and Hosting](Dedicated-Server-and-Hosting)
- [Contributing and Project Rules](Contributing-and-Project-Rules)
- [Editor Scripts and Tools](Editor-Scripts-and-Tools)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [Home](Home)
- [Architecture and Modules](Architecture-and-Modules)
- [One Year World Test](One-Year-World-Test)
