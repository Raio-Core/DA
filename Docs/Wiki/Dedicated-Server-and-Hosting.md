# Dedicated Server and Hosting

DarkAge is a server-authoritative MMO, so every gameplay system is written to run on a headless dedicated server with clients joining it. This page covers the build targets for server and client, the two ways to run a dedicated server (through the editor program with the launcher engine, or as a packaged `DAServer.exe` built with a source engine), the PowerShell and shell scripts that package, smoke-test, host and join, the server monitor window, the playtest launcher and release publishing, Pixel Streaming, and the Mac scripts. The default game port is UDP **7777**.

Sources: [Docs/Dedicated-Server.md](https://github.com/Raio-Core/DA/blob/master/Docs/Dedicated-Server.md) and the scripts in [scripts/](https://github.com/Raio-Core/DA/tree/master/scripts). In every command below, `<your engine folder>` is the Unreal Engine folder that contains `Engine\`, and `<your project folder>` holds `DA.uproject`. Put the `cd` line first in every PowerShell block (see [Build and Test Guide](Build-and-Test-Guide)).

---

## Two ways to run a server

| | Editor server | Packaged `DAServer.exe` |
|---|---|---|
| Engine | Launcher install of UE 5.9 | UE 5.9 **built from source** |
| Program | `UnrealEditor-Cmd.exe DA.uproject <map> -server` | `DAServer.exe` with cooked content |
| Use it for | Day-to-day testing on your PC | A rented server, load tests, outside playtests |
| Scripts | `smoke-server.ps1` (Editor mode), `host-server.ps1` | `package-server.ps1`, `smoke-server.ps1 -Mode Packaged`, `host-server.ps1 -UseStandaloneServer` |

The launcher engine cannot build `DAServer` or `DAClient`: Epic ships it without the Server and Client libraries, and UnrealBuildTool stops with "Server targets are not currently supported from this engine distribution". The scripts detect a launcher engine by the marker file `Engine\Build\InstalledBuild.txt` (`Test-DAInstalledEngine` in `server-common.ps1`).

---

## Targets

| Target | File | Type | Modules |
|---|---|---|---|
| `DAServer` | [DAServer.Target.cs](https://github.com/Raio-Core/DA/blob/master/Source/DAServer.Target.cs) | Server | `DA`, `DACharacters`, `DAGameplay`, `DASimulation`, `DAEncounters`, `DAQuests`, `DABuilding`, `DALivelihoods`, `DAExploration`, `DAAdmin` |
| `DAClient` | [DAClient.Target.cs](https://github.com/Raio-Core/DA/blob/master/Source/DAClient.Target.cs) | Client | The ten above plus `DAAdminUI`, `DAUI`, `DAAudio` |
| `DA` | [DA.Target.cs](https://github.com/Raio-Core/DA/blob/master/Source/DA.Target.cs) | Game (client and listen server) | All 13 |
| `DAEditor` | [DAEditor.Target.cs](https://github.com/Raio-Core/DA/blob/master/Source/DAEditor.Target.cs) | Editor | All 13 |

Rules:

- Every module with `"Type": "Runtime"` in `DA.uproject` must also be listed in `DAServer.Target.cs`.
- `ClientOnly` modules (`DAUI`, `DAAdminUI`, `DAAudio`) must **not** be in the server target. They are screens, sound and the admin panel; the server never loads them.
- `DAAdmin` is in every target, because admin commands run on the server and are typed on the client.

---

## Test with the launcher engine: `smoke-server.ps1`

Close the editor, build `DAEditor`, then:

```powershell
cd "<your project folder>"
.\scripts\smoke-server.ps1 -EngineDir "<your engine folder>"
```

What it does ([smoke-server.ps1](https://github.com/Raio-Core/DA/blob/master/scripts/smoke-server.ps1)):

1. Starts a headless server (`-server -nullrhi -nosound -unattended -nosplash -port=17777`) on the chosen map, with a separate save folder: it passes `-ini:Game:[/Script/DAGameplay.DAPersistenceSettings]:SaveFolderName=DarkAgeSmoke`, so the test player is saved in `Saved\DarkAgeSmoke`, never in the real server's `Saved\DarkAgeServer`.
2. Waits, up to `-TimeoutSeconds`, for each of these in the server log: `listening on port 17777`, `Bringing World ... up for play`, and `Saving: running from` (or `Saving: BLOCKED`). It stops if the server is not using the `DarkAgeSmoke` folder, before any test player can log in.
3. Starts one headless client to `127.0.0.1:17777` and waits for `Welcomed by server` in the client log and `Join succeeded` in the server log.
4. Waits `-HoldSeconds` and checks that both processes are still running, that neither log has `Fatal error` or `LogDAWorldPopulator: Error`, and that the server did not drop the client (`UNetConnection::Close` or `ChIndex == 0. Closing connection`).
5. Stops both processes and prints `PASSED` (exit code 0) or `FAILED: <reason>` with the last 10 matching error lines from each log (exit code 1).

Logs go to `Saved\Logs\Smoke\<timestamp>_server.log` and `_client.log` (plus `.stdout` and `.stderr`).

| Parameter | Default | Meaning |
|---|---|---|
| `-Mode` | `Editor` | `Editor` (UnrealEditor-Cmd `-server` and `-game`, launcher or source engine, no packaging) or `Packaged` (`DAServer.exe` and `DAClient.exe` from `package-server.ps1 -WithClient`) |
| `-EngineDir` | the author's launcher path; pass your engine folder | Engine root (Editor mode) |
| `-Map` | `Lvl_ThirdPerson` | Short name or a full `/Game/...` path |
| `-Port` | 17777 | Test port, so it never clashes with a real server on 7777 |
| `-TimeoutSeconds` | 600 | How long to wait for each log line |
| `-HoldSeconds` | 15 | How long both must stay up after the login |

Add `-Map Lvl_SunderedReach` for the big map.

### Map names (`server-common.ps1`)

Short map names only resolve while the editor's asset files are on disk; a cooked server needs the full path. `Resolve-DAMap` turns these short names into paths (anything starting with `/` is passed through; anything else is an error):

| Short name | Path |
|---|---|
| `Lvl_ThirdPerson` | `/Game/ThirdPerson/Lvl_ThirdPerson` |
| `Lvl_SunderedReach` | `/Game/DarkAge/Maps/Lvl_SunderedReach` |
| `Lvl_Hollow` | `/Game/DarkAge/Maps/Lvl_Hollow` |

`server-common.ps1` is dot-sourced by `host-server.ps1`, `package-server.ps1` and `smoke-server.ps1` and does nothing by itself. It also provides `Get-DAPackageDir` (`Saved\Packages\Win64`) and `Get-DAPackagedExe` (`Saved\Packages\Win64\Windows<Kind>\DA\Binaries\Win64\DA<Kind>.exe`, the real program rather than the small starter at the top of the package, so stopping its process stops the game).

---

## Build `DAServer.exe`

### 1. Build the engine from source (once)

1. Link your Epic account to GitHub (Epic account settings, Apps and Accounts) and accept the EpicGames invite.
2. Clone the 5.9 release next to the launcher engine, not over it (the clone and build need a few hundred GB free):

```powershell
git clone --depth 1 -b 5.9 https://github.com/EpicGames/UnrealEngine.git "<your source engine folder>"
cd "<your source engine folder>"
.\Setup.bat
.\GenerateProjectFiles.bat
.\Engine\Build\BatchFiles\Build.bat UnrealEditor Win64 Development -WaitMutex
.\Engine\Build\BatchFiles\Build.bat ShaderCompileWorker Win64 Development -WaitMutex
.\Engine\Build\BatchFiles\Build.bat UnrealPak Win64 Development -WaitMutex
```

### 2. Give the server its own project folder (once)

Both engines write to the project's `Binaries` and `Intermediate`, so sharing one folder makes each engine rebuild over the other. Use a git worktree:

```powershell
cd "<your project folder>"
git worktree add --detach "<your server project folder>" origin/master
```

Do **not** use **Switch Unreal Engine version** on `DA.uproject`: it replaces `"EngineAssociation": "5.9"` with an ID that only exists on your PC, and that file is shared through git. The scripts take the engine folder as a parameter instead.

Purchased packs and the Advanced Combat System plugin are not in git, so the worktree does not have them. No DarkAge C++ uses that plugin. Start with `Lvl_ThirdPerson`, the smallest map, and copy a pack over only if a cook fails without it.

### 3. Package: `package-server.ps1`

```powershell
cd "<your server project folder>"
.\scripts\package-server.ps1 -EngineDir "<your source engine folder>" -WithClient
.\scripts\smoke-server.ps1 -Mode Packaged
```

| Parameter | Default | Meaning |
|---|---|---|
| `-EngineDir` | required | A source-built engine folder. A launcher engine is refused with a message. |
| `-Maps` | `Lvl_ThirdPerson` | Maps to cook (comma separated, short names or paths). Only the maps named are cooked, so the first run stays small. Example `-Maps Lvl_ThirdPerson,Lvl_SunderedReach`. |
| `-Configuration` | `Development` | `Development`, `Test` or `Shipping` (Shipping compiles out the admin developer cheats) |
| `-WithClient` | off | Also build the matching `DAClient` |

It runs `RunUAT.bat BuildCookRun -project=... -noP4 -utf8output -unattended -platform=Win64 -server -serverplatform=Win64 -serverconfig=<Configuration> -build -cook -map=<maps joined with +> -stage -pak -archive -archivedirectory=Saved\Packages\Win64`, with `-client -clientconfig=<Configuration>` or `-noclient`. After a success it checks that each executable exists and prints `[DarkAge] Ready: <path>`. Output goes to `Saved\Packages\Win64\WindowsServer` and `WindowsClient`.

### 4. Run it

```powershell
cd "<your server project folder>"
.\scripts\host-server.ps1 -UseStandaloneServer -Map Lvl_ThirdPerson
```

It listens on UDP 7777. Open that port in the firewall for other machines.

---

## Host a 24/7 server: `host-server.ps1` and `host-server.sh`

`host-server.ps1` runs the server in a loop: when it exits, it waits 5 seconds and starts it again (Ctrl+C to stop).

```powershell
cd "<your project folder>"
.\scripts\host-server.ps1 -EngineDir "<your engine folder>"
.\scripts\host-server.ps1 -EngineDir "<your engine folder>" -Map Lvl_Hollow -Port 7778
.\scripts\host-server.ps1 -UseStandaloneServer -Map Lvl_ThirdPerson -Once
```

| Parameter | Default | Meaning |
|---|---|---|
| `-Map` | `Lvl_SunderedReach` | Short name or `/Game/...` path |
| `-Port` | 7777 | Game port |
| `-EngineDir` | the author's launcher path; pass your engine folder | Engine root (editor server) |
| `-UseStandaloneServer` | off | Run the packaged `DAServer.exe` instead of `UnrealEditor-Cmd.exe` |
| `-Once` | off | Run once and exit with the server's exit code (no restart loop) |

Arguments passed to the server: the map, `-server` (editor mode only, with the project file first), `-log -port=<Port> -unattended -NullRHI -nosound -abslog=<log>`. Each run logs to `Saved\Logs\Server_<map>_<timestamp>.log`.

`host-server.sh` is the Mac and shell version for the editor server: `./scripts/host-server.sh [map] [port]` (defaults `Lvl_SunderedReach`, 7777), engine folder from `UE_ENGINE_DIR` (default the launcher's shared Mac install), running `Engine/Binaries/Mac/UnrealEditor-Cmd` in the same restart loop and logging to `Saved/Logs/Server_<map>_<timestamp>.log`.

### Saves

The server's world and players are saved under `Saved\DarkAgeServer` (the persistence save folder); the smoke test uses `Saved\DarkAgeSmoke`. Admin files (bans, roles, bookmarks, props) live under `Saved\DAAdmin`, and the admin audit log is `Saved\Logs\DAAdminAudit.log` (see [Admin Suite and Debugging](Admin-Suite-and-Debugging)).

### Data staged with the game

`Config/DefaultGame.ini` stages two non-asset folders, both needed by a server:

```ini
[/Script/UnrealEd.ProjectPackagingSettings]
+DirectoriesToAlwaysCook=(Path="/Game/CraftResourcesIcons/Textures")
+DirectoriesToAlwaysStageAsUFS=(Path="DarkAge/Data")
+DirectoriesToAlwaysStageAsUFS=(Path="../Data/World")
```

`DarkAge/Data` holds the world content JSON read at runtime; `../Data/World` holds settlement sites and roads, read by the world populator (server) and the minimap (client). Without it a packaged Sundered Reach has no settlements or enemies.

---

## Join: `join-client.ps1` and `join-client.sh`

```powershell
cd "<your project folder>"
.\scripts\join-client.ps1 -EngineDir "<your engine folder>" -Server 192.0.2.10 -Port 7777
```

| Parameter | Default | Meaning |
|---|---|---|
| `-Server` | `127.0.0.1` | Server address |
| `-Port` | 7777 | Server port |
| `-EngineDir` | the author's launcher path; pass your engine folder | Engine root |
| `-ResX` / `-ResY` | 1280 / 720 | Window size |

It starts `UnrealEditor.exe DA.uproject <server>:<port> -game -windowed -ResX -ResY -log`, a debug client running from the editor program.

`join-client.sh [server] [port]` does the same on a Mac (`UnrealEditor.app/Contents/MacOS/UnrealEditor`, 1280 x 720, engine from `UE_ENGINE_DIR`).

A client must come from the same engine build as the server: a launcher-built `DA.exe` or editor client cannot join a source-built `DAServer.exe` (they carry different build numbers and the client is refused as outdated). Package the client with `-WithClient`.

---

## Server monitor window: `server-gui.ps1`

```powershell
cd "<your project folder>"
powershell -ExecutionPolicy Bypass -File .\scripts\server-gui.ps1
```

A Windows Forms window titled "DarkAge (DA) Dedicated Server Monitor" ([server-gui.ps1](https://github.com/Raio-Core/DA/blob/master/scripts/server-gui.ps1)):

| Control | Does |
|---|---|
| Map list | `Lvl_SunderedReach` (default) or `Lvl_Hollow` |
| Port box | 7777 |
| **Start 24/7** | Opens a new PowerShell window running `host-server.ps1 -Map <map> -Port <port>` (it uses that script's default engine folder) |
| **Stop** | Kills any process whose command line contains `host-server.ps1`, and any `UnrealEditor-Cmd*` or `DAServer*` process |
| **Join Local Client** | Runs `join-client.ps1 -Server 127.0.0.1 -Port <port>` |
| **Open Logs** | Opens `Saved\Logs` in Explorer |
| Status line | Every 2 s: `ONLINE \| PID \| UDP <port> LISTENING (or starting...) \| RAM: MB \| Uptime` or `OFFLINE` |
| Log box | The last 120 lines of the newest `Saved\Logs\Server_*.log` |

Stop also ends any other `UnrealEditor-Cmd` on the machine (a test run, for example).

---

## Playtest launcher and releases

### `DarkAge-Launcher.ps1` and `Start-DarkAge-Launcher.bat`

`Start-DarkAge-Launcher.bat` runs `DarkAge-Launcher.ps1` with `-NoProfile -ExecutionPolicy Bypass`. The launcher is a Windows Forms "DarkAge (DA) Playtest Launcher & Auto-Updater":

- **Install folder**: the repository when the script sits in a checkout (a `DA.uproject` one folder up); otherwise a `DarkAgeClient` folder on the second drive if present, or under the user's local app data.
- **Update feed**: it downloads a `version.json` manifest from the studio website and compares its `commit` with the installed one (from `local-version.json`, or `git rev-parse --short HEAD` in a checkout). It checks at start and every 60 s.
- **Check Updates**, **Close Client & Update** (asks to close a running `DA`, `DarkAge*` or `UnrealEditor` process; then `git pull origin master` in a checkout, or downloads and unpacks the manifest's `packageUrl` zip; then saves the manifest as `local-version.json`), and **Play DarkAge**.
- **Server list**: `127.0.0.1:7777` (local) and two LAN hosts hard-coded in the script (a PC and a Mac, both on 7777). Play starts `DA.exe <host>:<port> -windowed -ResX=1280 -ResY=720` if a packaged client is installed, else `scripts\join-client.ps1`.

### `publish-release.ps1`

```powershell
cd "<your project folder>"
.\scripts\publish-release.ps1 -EngineDir "<your engine folder>" -PackageWin64 -Notes "What changed"
```

| Parameter | Default | Meaning |
|---|---|---|
| `-EngineDir` | the author's launcher path | Engine root (only used with `-PackageWin64`) |
| `-PackageWin64` | off | Package a Win64 client with `RunUAT BuildCookRun -platform=Win64 -clientconfig=Development -cook -allmaps -build -stage -pak -archive` into `Saved\Release\Win64` and zip it as `Saved\Release\DarkAge-Win64.zip` |
| `-Notes` | a fixed release note | Text for the manifest |

It always zips the launcher (`DarkAge-Launcher.ps1` and `Start-DarkAge-Launcher.bat`) into `Saved\Release\DarkAge-Launcher.zip` and writes a `version.json` manifest: `game`, `version` (`0.2.<short commit>`), `commit`, `updatedAt`, `notes`, `launcherUrl`, `packageUrl` (set only with `-PackageWin64`). It then copies the manifest and zips into two website folders whose paths are hard-coded for the author's machine; edit `$Targets` before using it elsewhere.

---

## Pixel Streaming: `host-pixel-streaming.ps1`

```powershell
cd "<your project folder>"
.\scripts\host-pixel-streaming.ps1 -EngineDir "<your engine folder>" -Server 127.0.0.1:7777
```

| Parameter | Default | Meaning |
|---|---|---|
| `-EngineDir` | the author's launcher path | Engine root |
| `-Server` | `127.0.0.1:7777` | Game server the streamed client joins |
| `-StreamerPort` | 8888 | Pixel Streaming streamer port |
| `-HttpPort` | 8080 | Web page port |
| `-ResX` / `-ResY` | 1280 / 720 | Render size |

Steps: if the engine's `Engine\Plugins\Media\PixelStreaming2\Resources\WebServers\SignallingWebServer` is missing, it runs `get_ps_servers.bat` to download it; it starts `run_local.bat` with `--HttpPort` and `--StreamerPort`; then it launches `Saved\Release\Win64\DA.exe` if a packaged client exists, else `UnrealEditor.exe DA.uproject -game`, joining the server with `-RenderOffScreen -AudioMixer -PixelStreamingURL=ws://127.0.0.1:<StreamerPort>`. Players open `http://<host>:<HttpPort>` in a browser.

---

## Mac scripts

| Script | Does |
|---|---|
| `package-mac.sh` | Builds a standalone `DA.app` with `RunUAT.sh BuildCookRun -platform=Mac -clientconfig=Development -cook -allmaps -build -stage -pak -archive` into `Saved/Release/Mac`, then zips it as `Saved/Release/Mac/DarkAge-Mac.zip` with `ditto`. Needs UE 5.9 and Xcode on the Mac; engine from `UE_ENGINE_DIR`. |
| `host-mac-backup-server.sh [map] [port]` | 24/7 Mac backup server (defaults `Lvl_SunderedReach`, 7777). Uses the packaged `DA.app` binary with `-server` if one is found under `Saved/Release/Mac`, in a 5 s restart loop logging to `Saved/Logs/MacBackupServer_<map>_<timestamp>.log`; otherwise falls back to `host-server.sh`. |
| `host-server.sh`, `join-client.sh`, `build-and-test.sh` | Mac versions of the PowerShell scripts (see above and [Build and Test Guide](Build-and-Test-Guide)). |
| `sync-to-mac.ps1` | From Windows, copies `Source`, `Config`, `scripts` and `DA.uproject` to a Mac over `scp`. Parameters `-MacHost`, `-MacUser`, `-RemoteDaDir`; the defaults are the author's LAN address, user and folder, so pass your own. It then prints the next steps (`chmod +x scripts/*.sh`, `package-mac.sh`, `host-mac-backup-server.sh`, open the app). |

---

## When something goes wrong

- **Client refused as outdated or incompatible**: server and client must come from the same engine build. Package the client with `-WithClient`.
- **`Could not read .../sundered_reach_sites.json`**: `Data/World` was not staged; check `DirectoriesToAlwaysStageAsUFS` in `Config/DefaultGame.ini`.
- **A new module is missing on the server**: add the `Runtime` module to `DAServer.Target.cs`.
- **Smoke test says the server is not using the DarkAgeSmoke folder**: the persistence settings override did not take; the script stops before a test player can reach the real save.
- **"Server targets are not currently supported"**: you are using the launcher engine for `DAServer`; use a source build, or run the editor server.

---

## Not covered yet

Accounts and a login service (players are identified by the engine's local `NULL` online service, so an ID belongs to a machine or session, not a person), a database, and a Linux server build.

---

## Related pages

- [Build and Test Guide](Build-and-Test-Guide)
- [Admin Suite and Debugging](Admin-Suite-and-Debugging)
- [CI and Automation](CI-and-Automation)
- [Contributing and Project Rules](Contributing-and-Project-Rules)
- [Home](Home)
- [Networking and Server Authority](Networking-and-Server-Authority)
- [Architecture and Modules](Architecture-and-Modules)
