# Dedicated server

There are two ways to run DarkAge as a headless dedicated server.

| | Editor server | `DAServer.exe` |
|---|---|---|
| Engine | Launcher install of UE 5.9 | UE 5.9 **built from source** |
| Program | `UnrealEditor-Cmd.exe DA.uproject <map> -server` | Packaged `DAServer.exe` with cooked content |
| Use it for | Day-to-day testing on your PC | A rented server, load tests, outside playtests |

The launcher engine cannot build `DAServer` or `DAClient`. Epic ships it without the Server and Client libraries, and
UnrealBuildTool stops with "Server targets are not currently supported from this engine distribution". Epic's
[dedicated server guide](https://dev.epicgames.com/documentation/unreal-engine/setting-up-dedicated-servers-in-unreal-engine)
requires a source build.

## Test with the launcher engine

Close the editor, build `DAEditor`, then from the project folder:

```powershell
.\scripts\smoke-server.ps1
```

It loads `Lvl_SunderedReach` with no window, waits for the server to listen on UDP 17777, logs one headless client in,
checks both are still running 15 seconds later, and stops them. It prints `PASSED` (exit code 0) or `FAILED` with the last
errors (exit code 1). Logs go to `Saved\Logs\Smoke`. The test player is saved in `Saved\DarkAgeSmoke`, never in the real
server's `Saved\DarkAgeServer`.

Add `-Map Lvl_Hollow` for the small combat arena. To keep a server running, use `host-server.ps1`, and
`join-client.ps1` to play on it.

## Build `DAServer.exe`

### 1. Build the engine from source (once)

1. Link your Epic account to GitHub (Epic account settings, Apps and Accounts) and accept the EpicGames invite.
2. Clone the 5.9 release next to the launcher engine, not over it. The clone and build take a lot of disk space, so
   check there are a few hundred GB free first.

   ```powershell
   git clone --depth 1 -b 5.9 https://github.com/EpicGames/UnrealEngine.git "D:\Game Engines\UE_5.9_Source"
   cd "D:\Game Engines\UE_5.9_Source"
   .\Setup.bat
   .\GenerateProjectFiles.bat
   .\Engine\Build\BatchFiles\Build.bat UnrealEditor Win64 Development -WaitMutex
   .\Engine\Build\BatchFiles\Build.bat ShaderCompileWorker Win64 Development -WaitMutex
   .\Engine\Build\BatchFiles\Build.bat UnrealPak Win64 Development -WaitMutex
   ```

### 2. Give the server its own project folder (once)

Both engines write to the project's `Binaries` and `Intermediate`. Sharing one folder makes each engine rebuild over the
other. A git worktree avoids that:

```powershell
cd "D:\Work Station\Projects\UE\DA"
git worktree add --detach "D:\Work Station\Projects\UE\DA-Server" origin/master
```

Do not use **Switch Unreal Engine version** on `DA.uproject`. It replaces `"EngineAssociation": "5.9"` with an ID that only
exists on your PC, and that file is shared through git. The scripts pass the engine folder instead.

Purchased packs and the Advanced Combat System plugin are not in git, so the worktree does not have them. No DarkAge C++
uses that plugin. `Lvl_SunderedReach` uses meshes and materials from several packs (see `.gitignore`); copy those packs
over first, or expect cook warnings and missing meshes.

### 3. Package and test

```powershell
cd "D:\Work Station\Projects\UE\DA-Server"
.\scripts\package-server.ps1 -EngineDir "D:\Game Engines\UE_5.9_Source" -WithClient
.\scripts\smoke-server.ps1 -Mode Packaged
```

Output goes to `Saved\Packages\Win64\WindowsServer` and `WindowsClient`. Pick maps with
`-Maps Lvl_SunderedReach,Lvl_Hollow`. Always include `Lvl_SunderedReach`: it is the default map, which a client opens first.

### 4. Run it

```powershell
.\scripts\host-server.ps1 -UseStandaloneServer -Map Lvl_SunderedReach
```

It listens on UDP 7777. Open that port in the firewall for other machines.

## When something goes wrong

- **Client is refused as outdated or incompatible.** Server and client must come from the same engine build. The launcher
  engine and a source engine carry different build numbers, so a launcher-built `DA.exe` or editor client cannot join a
  source-built `DAServer.exe`. Package the client with `-WithClient`.
- **`Could not read .../sundered_reach_sites.json`.** `Data/World` was not staged. Check `DirectoriesToAlwaysStageAsUFS` in
  `Config/DefaultGame.ini`.
- **A new module is missing on the server.** Every `Runtime` module in `DA.uproject` must also be listed in
  `Source/DAServer.Target.cs`. `ClientOnly` modules (`DAUI`, `DAAdminUI`) must not be.

## Not covered yet

Accounts and login service (players are identified by the engine's local `NULL` online service, so an ID belongs to a
machine or session, not a person), a database, and a Linux server build.
