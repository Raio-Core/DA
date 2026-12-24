# Contributing to DarkAge

Thank you for helping with DarkAge. The full rules, with the reasons behind them, are on the wiki page [Contributing and Project Rules](Docs/Wiki/Contributing-and-Project-Rules.md). This file is the short version.

## Setup

- Unreal Engine 5.9 and Visual Studio 2022 with the game development workload (C++).
- Git with LFS: run `git lfs install` once before cloning.
- Build and test steps: [Compiling on Windows](Docs/Compiling-on-Windows.md) and the [Build and Test Guide](Docs/Wiki/Build-and-Test-Guide.md).

## Project rules

1. **The server decides.** Gameplay rules are server-authoritative C++. Blueprints and data assets tune numbers and looks, never rules.
2. **One set of item data.** NPCs and players use the same item definitions and recipe data assets. Don't rename shipped item or recipe assets; add a redirect.
3. **No actors needed to read the world.** The NPC simulation reads and changes inventories without spawning actors. Write new systems as plain structs with pure rules, plus a thin component or actor for the world and replication.
4. **Never trust the client with items or coin.** Clients send requests with IDs and counts; the server checks ownership, distance, rate limits and every rule, then moves items and coin itself.
5. **One branch per change.** Branch from the latest `master` (`feature/…`, `fix/…`, `chore/…`, `docs/…`), open a draft pull request, and say what changed and how you verified it. Stacked pull requests say which branch they sit on and the merge order.
6. **Ask before destructive steps:** deleting files, rewriting git history or force-pushing.

## Assets

- `.uasset` and `.umap` files are stored in Git LFS. The free LFS tier is 1 GB, so purchased asset packs **never** go in git. Keep them on your machine only.
- The project's own content lives in `Content/DarkAge/`, grouped by feature. Commit only assets that are actually placed or used.
- Code must never hard-require a purchased pack; missing packs fall back to placeholders.

## Code

- Follow the Unreal coding standard as used in `Source/`: `PascalCase` names, `b` prefix for booleans, `U`/`A`/`F`/`E`/`I` type prefixes, the module's `_API` macro on exported types.
- Keep tunables in settings classes (Project Settings > Game > DarkAge …), data assets or JSON.
- Avoid local variables that shadow members or other locals: Unreal treats warnings C4456–C4459 as errors, including clashes between test files in unity builds.
- Every system gets automation tests named `DA.<Module>.<System>…`. Run them with the filter `DA.` (with the dot).

## Commits and pull requests

- Write commit messages as short plain sentences that say what changed (a scope prefix such as `fix(ui):` is fine).
- Add a line to [CHANGELOG.md](CHANGELOG.md) under `[Unreleased]`. Mark work that has not been compiled in Unreal as "(unbuilt)".
- Update the matching page in [`Docs/Wiki`](Docs/Wiki/Home.md) when behaviour changes. The wiki is published from that folder on every merge to `master`.

## Conduct

Be kind and constructive. This project follows the [Contributor Covenant](https://www.contributor-covenant.org/version/2/1/code_of_conduct/).
