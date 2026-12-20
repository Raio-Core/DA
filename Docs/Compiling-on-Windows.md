# Compiling DarkAge on Windows

A step-by-step guide for building the project on your own PC, running the tests and trying a branch from a pull
request. It assumes nothing beyond having the Epic Games Launcher.

Paths below use the ones in this repo's notes. Change them if yours differ:

- Engine: `D:\Game Engines\UE_5.9` (wherever the launcher installed Unreal Engine 5.9)
- Project: `D:\Work Station\Projects\UE\DA` (the folder that holds `DA.uproject`)

Both paths have spaces, so always keep the quote marks shown in the commands.

---

## 1. One-time setup

1. **Unreal Engine 5.9.** In the Epic Games Launcher: Unreal Engine → Library → add version 5.9 and install it.
2. **Visual Studio with the C++ game tools.** Install Visual Studio (Community is free). Then open the
   *Visual Studio Installer*, click **More → Import configuration**, and choose the `.vsconfig` file in the project
   folder. It ticks exactly the parts Unreal needs (C++ desktop and game development, the Windows SDK, the MSVC
   compiler, Clang). Click **Install**.
3. **Git and Git LFS.** Install [Git for Windows](https://git-scm.com/download/win), then open PowerShell and run
   `git lfs install` once.
4. Optional, for trying pull requests: [GitHub CLI](https://cli.github.com/) (`gh`), then `gh auth login`.

---

## 2. Get the code you want to build

If you already have the project folder, open PowerShell in it and update it:

```powershell
cd "D:\Work Station\Projects\UE\DA"
git fetch origin
git checkout master
git pull
```

**To try a pull request** (for example PR 58), either:

```powershell
gh pr checkout 58
```

or, without the GitHub CLI, check out the branch named on the PR page:

```powershell
git fetch origin
git checkout feature/lore-enemies-on-wildlife
```

Many PRs are *stacked*: each PR's description says which PR it sits on and the order to merge them. Merge in that
order so each one lands on the code it was written against.

---

## 3. Generate the Visual Studio project files

Do this the first time, and again whenever a PR adds or removes source files or modules (most do).

- Easy way: in File Explorer, right-click `DA.uproject` → **Generate Visual Studio project files**.
  (On Windows 11 you may need **Show more options** first.)
- Command line:

```powershell
& "D:\Game Engines\UE_5.9\Engine\Build\BatchFiles\GenerateProjectFiles.bat" "D:\Work Station\Projects\UE\DA\DA.uproject"
```

This writes `DA.sln` next to `DA.uproject`.

---

## 4. Build the editor

**Close the Unreal Editor first.** A build while the editor is open is refused (Live Coding holds the files).

### Option A: Visual Studio

1. Open `DA.sln`.
2. In the toolbar, set the configuration to **Development Editor** and the platform to **Win64**.
3. In Solution Explorer, right-click **DA** (under *Games*) → **Set as Startup Project**.
4. **Build → Build Solution** (Ctrl+Shift+B). The first build takes a while; later ones only rebuild what changed.
5. Errors appear in the **Error List** window. The **Output** window has the full log; search it for `error`.

### Option B: command line (no Visual Studio window)

```powershell
& "D:\Game Engines\UE_5.9\Engine\Build\BatchFiles\Build.bat" DAEditor Win64 Development -Project="D:\Work Station\Projects\UE\DA\DA.uproject" -WaitMutex
```

It ends with `Result: Succeeded` or a list of errors with file names and line numbers.

Then open the project as usual (double-click `DA.uproject`).

---

## 5. Run the automation tests

Run tests **by area**, as the project notes ask, not with one `RunTests DA` for everything. Close the editor, then:

```powershell
& "D:\Game Engines\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "D:\Work Station\Projects\UE\DA\DA.uproject" -ExecCmds="Automation RunTests DA.Encounters;Quit" -unattended -nullrhi -nosound -log
```

Swap `DA.Encounters` for any of these filters (several at once: separate them with `+`, for example
`DA.Encounters+DA.Livelihoods`):

| Filter | What it covers |
|---|---|
| `DA.Gameplay` | items, inventory, equipment, markets, zones, infamy, guilds, saving |
| `DA.Simulation` | NPC simulation, memories, rumour, families, naming, world time, world names |
| `DA.Encounters` | enemies, animals, bosses, spawn tables |
| `DA.Quests` | quests, dialogue, work orders |
| `DA.Livelihoods` | gathering, hirelings, battles, shops |
| `DA.UI` | screen logic (words, buttons, formatting) |
| `DA.Admin` | admin commands, overlays, disconnect messages |

At the end the log prints how many tests ran and which failed. The full log is in
`D:\Work Station\Projects\UE\DA\Saved\Logs\DA.log`; search it for `Test Completed` or `Error`.

You can also run them in the editor: **Tools → Test Automation**, tick the tests under `DA`, press **Start Tests**.

---

## 6. Play it with a server and clients

In the editor, next to the Play button: **Play options (⋮) → Net Mode → Play As Listen Server** (or
**Play As Client** for a separate server), and set **Number of Players** to 2. Press Play.

---

## 7. A packaged dedicated server needs a source-built engine

Everything above works with the launcher engine, including playing as a server in the editor. What the launcher
engine **cannot** do is build the `DAServer` target (a packaged, headless dedicated server). For that you need Unreal
Engine built from source:

1. Link your Epic account to GitHub (Epic account settings → Apps and Accounts → GitHub) and accept the invite to the
   EpicGames organisation.
2. Clone the matching release branch of `EpicGames/UnrealEngine`, run `Setup.bat`, then `GenerateProjectFiles.bat`,
   and build the `UE5` solution in **Development Editor**.
3. Right-click `DA.uproject` → **Switch Unreal Engine version** → pick the source build.
4. Build the server: `Build.bat DAServer Win64 Development -Project="...\DA.uproject"`, or package it from the
   editor with **Platforms → Windows → Server**.

Leave this until you need a real server; the editor's server modes cover day-to-day testing.

---

## When something goes wrong

- **"Unable to build while Live Coding is active"**: close the editor and build again.
- **"Could not find a part of the path" or a command splits at a space**: a path lost its quote marks.
- **Missing module or "could not be compiled. Try rebuilding from source manually"**: regenerate the project files
  (step 3), then build from Visual Studio or Build.bat to see the real error.
- **Errors in a file a PR changed**: note the file and line from the Error List and send them back on that PR; the
  code in open PRs was written without an Unreal compiler, so a first build often turns up a few small mistakes.
