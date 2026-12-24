# CI and Automation

DarkAge uses GitHub Actions for three jobs: a lint and an optional full Unreal build-and-test (`ci.yml`), a fast engine-free pre-build check that catches the MSVC-only compile errors that have cost full local builds (`precompile-check.yml`), and publishing this wiki from `Docs/Wiki` (`wiki-sync.yml`). Dependabot keeps the action versions current, CODEOWNERS routes reviews, and a Qodana configuration is present for JetBrains static analysis. GitHub-hosted runners have no Unreal Engine, so anything that compiles the game runs on a self-hosted Windows runner that is switched on with a repository variable.

Sources: [.github/workflows](https://github.com/Raio-Core/DA/tree/master/.github/workflows), [.github/dependabot.yml](https://github.com/Raio-Core/DA/blob/master/.github/dependabot.yml), [.github/CODEOWNERS](https://github.com/Raio-Core/DA/blob/master/.github/CODEOWNERS), [qodana.yaml](https://github.com/Raio-Core/DA/blob/master/qodana.yaml), [scripts/ci](https://github.com/Raio-Core/DA/tree/master/scripts/ci).

---

## Overview

| Workflow | Name in Actions | Triggers | Runner | Needs Unreal? |
|---|---|---|---|---|
| `ci.yml` | DA CI | push and pull request to `master` or `develop`; manual | Lint: `ubuntu-latest`. Build: self-hosted Windows with UE 5.9 | Build job only |
| `precompile-check.yml` | Pre-build check | every pull request; push to `master` or `develop`; manual | `ubuntu-latest` | No |
| `wiki-sync.yml` | Wiki Sync | push to `master` that changes `Docs/Wiki`; manual | `ubuntu-latest` | No |

```mermaid
flowchart LR
    PR[Pull request or push] --> L[DA CI: Lint<br/>ubuntu, ~seconds]
    PR --> P[Pre-build check<br/>ubuntu, under 5 min]
    L --> B{UE_SELF_HOSTED == 'true'<br/>and not a fork?}
    B -- yes --> BE[Build DAEditor<br/>Compile all Blueprints<br/>Run DA. tests]
    B -- yes --> BG[Build DA]
    B -- no --> X[Build skipped]
    M[Push to master changing Docs/Wiki] --> W[Wiki Sync: publish Docs/Wiki]
```

---

## `ci.yml` (DA CI)

### Triggers and concurrency

```yaml
on:
  push:         { branches: [master, develop] }
  pull_request: { branches: [master, develop] }
  workflow_dispatch:
concurrency:
  group: ci-${{ github.ref }}
  cancel-in-progress: true
```

A new push to the same branch or PR cancels the run in progress.

### Job `lint` (Lint)

`ubuntu-latest`, 10-minute timeout, checkout without LFS (`actions/checkout@v7`, `lfs: false`). Three steps:

| Step | What it checks | Fails when |
|---|---|---|
| Validate .uproject JSON | `python3 -c "import json; json.load(open('DA.uproject'))"` | `DA.uproject` is not valid JSON |
| Header and source checks | Walks `Source/` for `.h`, `.cpp`, `.cs` | A header has no `#pragma once`, or any file still contains the template names `TP_THIRDPERSON_API` or `LogTP_ThirdPerson`. Each problem is printed as a GitHub `::error::` annotation. |
| Binary assets are LFS pointers | Reads the first 40 bytes of every tracked `*.uasset` and `*.umap` | A file is not a Git LFS pointer (lists up to 20 offenders) |

### Job `build` (Build (DAEditor) and Build (DA))

Runs only when **both**:

- the repository variable `UE_SELF_HOSTED` is `'true'` (so CI never hangs waiting for a runner that is not registered), and
- the event is not a pull request from a fork (`github.event.pull_request.head.repo.full_name == github.repository`). The repository is public, so the self-hosted runner never runs code from forks.

`needs: lint`, `runs-on: [self-hosted, windows, unreal]`, 90-minute timeout, matrix `target: [DAEditor, DA]` with `fail-fast: false`, environment `UE_ROOT` from the repository variable of the same name. Checkout with `lfs: true` and `clean: false` (keeps `Intermediate` and `Binaries` between runs for faster builds).

| Step | Runs for | Command |
|---|---|---|
| Build | both targets | `& "$env:UE_ROOT\Engine\Build\BatchFiles\Build.bat" <target> Win64 Development "-Project=$env:GITHUB_WORKSPACE\DA.uproject" -WaitMutex -NoHotReload` |
| Compile all Blueprints | `DAEditor` | `UnrealEditor-Cmd.exe DA.uproject -run=CompileAllBlueprints -unattended -nopause -nosplash -NullRHI -stdout` |
| Run automation tests | `DAEditor` | `UnrealEditor-Cmd.exe DA.uproject -ExecCmds="Automation RunTests DA.;Quit" -unattended -nopause -nosplash -NullRHI -nosound -stdout -TestExit="Automation Test Queue Empty"` |

Each step exits with the tool's exit code. Note the test filter is `DA.` with the dot (see [Build and Test Guide](Build-and-Test-Guide)).

### Setting up the self-hosted runner (one time)

1. Repository Settings > Actions > Runners > **New self-hosted runner** (Windows). Give it the labels `self-hosted`, `windows`, `unreal`.
2. Install Unreal Engine 5.9, Visual Studio with the C++ game tools (import `.vsconfig`), and Git LFS on that machine.
3. Repository Settings > Secrets and variables > Actions > **Variables**:
   - `UE_SELF_HOSTED` = `true`
   - `UE_ROOT` = the engine folder on the runner (the one that contains `Engine\`).

Until `UE_SELF_HOSTED` is set, only the lint job runs, and the build jobs show as skipped.

---

## `precompile-check.yml` (Pre-build check)

Runs `scripts/ci/precompile_check.py` on every pull request and on pushes to `master` and `develop` (and by hand), on `ubuntu-latest` with a 5-minute timeout: checkout without LFS (`actions/checkout@v4`), Python 3.12 (`actions/setup-python@v5`), `pip install -r scripts/ci/requirements.txt` (`tree-sitter==0.27.0`, `tree-sitter-cpp==0.23.4`), then the check. It needs no Unreal and finishes in seconds.

Run it locally before a long Unreal build:

```
python3 -m pip install -r scripts/ci/requirements.txt
python3 scripts/ci/precompile_check.py
python3 scripts/ci/precompile_check.py --only-module DAUI --only-module DAAdmin
```

| Option | Meaning |
|---|---|
| `--repo DIR` | Repository root (default: two folders above the script) |
| `--only-module NAME` | Check only these modules (repeatable); the Windows-macro and recipe-data checks still run on everything |

Output is one line per problem, `file:line: CODE message`, sorted and de-duplicated, plus `::error file=...,line=...,title=CODE::message` annotations when `GITHUB_ACTIONS` is set, and a summary on stderr (`precompile_check: N error(s) in N files, N s`). Exit code 1 when anything is found.

### What it checks

| Code | Problem | How it finds it |
|---|---|---|
| `C4456` | A local hides another local in an outer scope | Walks every function body with a scope stack |
| `C4457` | A local hides a function parameter | Same |
| `C4458` | A local or parameter hides a data member of its class, including members inherited from DarkAge base classes and from engine classes (`UWidget::Slot`, `AActor::Owner`, `ABrush::Brush`) | Collects class fields from every header and `.cpp`; engine members come from `scripts/ci/ue_known_members.py` (`UE_MEMBERS`, with `UE_BASES` giving each engine class's parent) |
| `C4459` | A local or parameter hides a namespace-scope variable, including names leaked into later files of the same unity build by a file-scope `using namespace` or an anonymous namespace | Tracks namespace-scope variables and `using` directives per module in file order |
| `C2065` / `C2872` | The flags argument of `IMPLEMENT_SIMPLE_AUTOMATION_TEST` is not visible at file scope, is ambiguous, or only works because an earlier file in the unity build declares it or pulls it in | Resolves each name in the flags expression at the macro's line; `EAutomationTestFlags...` names are always allowed |
| `WINMACRO` | A name that `windows.h` defines as a macro (`FormatMessage`, `ReplaceFile` and 155 more in `WINDOWS_MACROS`) used as an identifier | Text scan of every file |
| `DATA` | A preset recipe in `DAItemPresets.cpp` with no crafting station in `FDACraftingRules::GetPresetStation` (and not listed as hand-made in `DACraftingStationTests.cpp`), or not trained by exactly one crafting skill in `DASkillPresets.cpp` | Mirrors the tests `DA.Gameplay.Loop.Crafting.StationRules` and `DA.Gameplay.Skills.Wiring.EveryPresetRecipeHasASkill` |

### How it models Unreal

- C++ is parsed with tree-sitter after blanking Unreal macros the parser cannot read (`UCLASS`, `UPROPERTY`, `GENERATED_BODY`, `*_API` and so on, keeping line numbers) and resolving simple preprocessor branches.
- **Unity builds** are modelled the way UnrealBuildTool builds them: every `.cpp` file of a module is read in path order as one translation unit. UBT really splits large modules into several unity files; the check is deliberately stricter (one unit) because the split moves as files are added.
- Engine headers are not available on a GitHub runner, which is why inherited engine members are listed by hand. When MSVC reports a new C4458 against an engine member, add the name to `ue_known_members.py`.

The background for each check is on [Build and Test Guide](Build-and-Test-Guide) under "Known build traps".

---

## `wiki-sync.yml` (Wiki Sync)

Publishes every page in `Docs/Wiki` to the GitHub wiki (`https://github.com/Raio-Core/DA/wiki`) on each push to `master` that changes `Docs/Wiki`, and can be run by hand (Actions > Wiki Sync > Run workflow). The wiki is therefore written and reviewed like code: edit or add a page under `Docs/Wiki/` in a pull request, and once it merges the wiki follows.

Page conventions for `Docs/Wiki` (also see the existing pages):

- One Markdown file per page; the file name without `.md` is the page name, and links between pages use it (`[Build and Test Guide](Build-and-Test-Guide)`).
- `Home.md` is the wiki's front page, `_Sidebar.md` the sidebar and `_Footer.md` the footer.
- Links to source files use full GitHub URLs (`https://github.com/Raio-Core/DA/blob/master/Source/...`).

---

## Dependabot (`.github/dependabot.yml`)

Version 2 configuration, three ecosystems, all checked **weekly on Monday at 02:00**:

| Ecosystem | Directory | Labels | Commit prefix |
|---|---|---|---|
| `github-actions` | `/` | `github-actions`, `dependencies` | `chore(github-actions)` |
| `docker` | `/` | `docker`, `dependencies` | (none set) |
| `nuget` | `/` | `nuget`, `dependencies` | (none set) |

Only the GitHub Actions entry has anything to update today: there is no Dockerfile and no NuGet project in the repository (UnrealBuildTool's own .NET dependencies come with the engine). The workflows currently pin `actions/checkout@v7` and `actions/setup-node@v7` in `ci.yml` and the wiki workflow, but `actions/checkout@v4` and `actions/setup-python@v5` in `precompile-check.yml`.

---

## CODEOWNERS (`.github/CODEOWNERS`)

GitHub requests reviews automatically from the code owners of the files a PR touches. The file names the repository's two owner accounts:

| Paths | Owners |
|---|---|
| `*` (fallback), `/Source/DA/`, `/Source/DACharacters/`, `/DA.uproject`, `/.github/workflows/`, `/README.md`, `/CONTRIBUTING.md`, `/CHANGELOG.md`, `/LICENSE`, `/SECURITY.md`, `/Plugins/` | Both owner accounts |
| `/*.Build.cs`, `/*.Target.cs`, `/Config/`, `/.github/dependabot.yml`, `/Content/Characters/`, `/Content/Input/`, `/Content/ThirdPerson/`, `/Content/Variant_Combat/`, `/Content/Variant_Platforming/`, `/Content/Variant_SideScrolling/` | One owner account (build, config and template content) |

The patterns `/*.Build.cs` and `/*.Target.cs` only match files at the repository root; the real ones live under `Source/`, so in practice the `*` fallback applies to them. The newer modules (`DAGameplay`, `DASimulation`, `DAUI` and the rest) and `Content/DarkAge/` also fall back to `*`.

---

## Qodana (`qodana.yaml`)

Configuration for JetBrains Qodana static analysis: `version: "1.0"`, `ide: QDNET` (the .NET/C++ linter, run without a container in CI), profile `qodana.starter`. Include and exclude lists, a bootstrap command, plugins and failure conditions (severity thresholds, coverage, licence checks) are present only as commented examples. No workflow in `.github/workflows` runs Qodana on master, so it is used from a JetBrains IDE or a separately configured Qodana run.

---

## Local equivalents

| CI step | Run it yourself |
|---|---|
| Lint: `.uproject` JSON | `python3 -c "import json; json.load(open('DA.uproject'))"` |
| Pre-build check | `python3 scripts/ci/precompile_check.py` |
| Build and tests | `.\scripts\build-and-test.ps1 -EngineDir "<your engine folder>"` (see [Build and Test Guide](Build-and-Test-Guide)) |
| Dedicated server smoke test (not in CI) | `.\scripts\smoke-server.ps1` (see [Dedicated Server and Hosting](Dedicated-Server-and-Hosting)) |

---

## Known gaps

- The Unreal build, Blueprint compile and test run only happen when the self-hosted runner is registered and `UE_SELF_HOSTED` is `true`; otherwise only lint and the pre-build check guard a PR.
- No CI job runs the dedicated-server smoke test, a packaging step or the `plan_discoveries.py --check` data check.
- Dependabot watches `docker` and `nuget` ecosystems that the repository does not use.
- Action versions differ between workflows (`checkout@v4` versus `@v7`).
- CODEOWNERS root-only patterns for `*.Build.cs` and `*.Target.cs` do not match the files under `Source/`.

---

## Related pages

- [Build and Test Guide](Build-and-Test-Guide)
- [Contributing and Project Rules](Contributing-and-Project-Rules)
- [Editor Scripts and Tools](Editor-Scripts-and-Tools)
- [Dedicated Server and Hosting](Dedicated-Server-and-Hosting)
- [Home](Home)
- [Architecture and Modules](Architecture-and-Modules)
