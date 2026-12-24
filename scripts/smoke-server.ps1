# Starts a headless dedicated server, logs one headless client in, and checks that the server is still up afterwards.
# Exit code 0 = passed, 1 = failed. Logs go to Saved\Logs\Smoke.
#   Editor mode   : launcher or source engine, no packaging needed (UnrealEditor-Cmd -server and -game).
#   Packaged mode : DAServer.exe and DAClient.exe from package-server.ps1 -WithClient.
param(
    [ValidateSet("Editor", "Packaged")]
    [string]$Mode = "Editor",
    [string]$EngineDir = "D:\Game Engines\UE_5.9",
    [string]$Map = "Lvl_SunderedReach",
    [int]$Port = 17777,
    [int]$TimeoutSeconds = 600,
    [int]$HoldSeconds = 15
)

. (Join-Path $PSScriptRoot "server-common.ps1")

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ProjectFile = Join-Path $ProjectRoot "DA.uproject"
$MapPath = Resolve-DAMap $Map
$LogDir = Join-Path (Join-Path (Join-Path $ProjectRoot "Saved") "Logs") "Smoke"
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null
$Stamp = Get-Date -Format "yyyyMMdd_HHmmss"
$ServerLog = Join-Path $LogDir "${Stamp}_server.log"
$ClientLog = Join-Path $LogDir "${Stamp}_client.log"

if ($Mode -eq "Editor") {
    $ServerExe = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
    $ClientExe = $ServerExe
    $ServerArgs = @("`"$ProjectFile`"", $MapPath, "-server")
    $ClientArgs = @("`"$ProjectFile`"", "127.0.0.1:$Port", "-game")
} else {
    $ServerExe = Get-DAPackagedExe $ProjectRoot "Server"
    $ClientExe = Get-DAPackagedExe $ProjectRoot "Client"
    $ServerArgs = @($MapPath)
    $ClientArgs = @("127.0.0.1:$Port")
}
foreach ($Exe in @($ServerExe, $ClientExe)) {
    if (-not (Test-Path $Exe)) {
        Write-Error "Not found: $Exe"
        exit 1
    }
}

# A separate save folder, so the test player never lands in the real server's world.
$SmokeSaves = "DarkAgeSmoke"
$Headless = @("-nullrhi", "-nosound", "-unattended", "-nosplash")
$ServerArgs += $Headless + @("-port=$Port", "-abslog=`"$ServerLog`"",
    "-ini:Game:[/Script/DAGameplay.DAPersistenceSettings]:SaveFolderName=$SmokeSaves")
$ClientArgs += $Headless + @("-abslog=`"$ClientLog`"")

function Test-Log([string]$Path, [string]$Pattern) {
    return (Test-Path $Path) -and [bool](Select-String -Path $Path -Pattern $Pattern -Quiet)
}

function Wait-Log([string]$What, [string]$Path, [string]$Pattern) {
    $Deadline = (Get-Date).AddSeconds($TimeoutSeconds)
    while ($true) {
        # Read the exit state first: a line written just before an exit is still found below.
        $Exited = @($script:Started | Where-Object { $_.HasExited })
        if (Test-Log $Path $Pattern) {
            Write-Host "  ok    $What"
            return
        }
        if ($Exited.Count -gt 0) { throw "$What`: process $($Exited[0].Id) exited early (code $($Exited[0].ExitCode))" }
        if ((Get-Date) -gt $Deadline) { throw "$What`: not seen within $TimeoutSeconds s" }
        Start-Sleep -Milliseconds 500
    }
}

function Start-Headless([string]$Exe, [string[]]$Arguments, [string]$Log) {
    $Proc = Start-Process -FilePath $Exe -ArgumentList $Arguments -PassThru `
        -RedirectStandardOutput "$Log.stdout" -RedirectStandardError "$Log.stderr"
    # Touching the handle keeps ExitCode readable after the process ends (Windows PowerShell 5.1).
    $null = $Proc.Handle
    $script:Started += $Proc
}

$Started = @()
$Failure = $null
Write-Host "[DarkAge smoke] $Mode, $MapPath, port $Port"
try {
    Start-Headless $ServerExe $ServerArgs $ServerLog
    Wait-Log "server listening on port $Port" $ServerLog "listening on port $Port\b"
    Wait-Log "map up for play" $ServerLog "Bringing World .* up for play"
    Wait-Log "saving started" $ServerLog "Saving: (running from|BLOCKED)"
    if (-not (Test-Log $ServerLog "Saving: running from .*$SmokeSaves")) {
        throw "server is not using the $SmokeSaves save folder; stopped before a test player could log in"
    }

    Start-Headless $ClientExe $ClientArgs $ClientLog
    Wait-Log "client welcomed" $ClientLog "Welcomed by server"
    Wait-Log "client logged in" $ServerLog "Join succeeded"

    Start-Sleep -Seconds $HoldSeconds
    foreach ($Proc in $Started) {
        if ($Proc.HasExited) { throw "process $($Proc.Id) exited within $HoldSeconds s of the login (code $($Proc.ExitCode))" }
    }
    foreach ($Log in @($ServerLog, $ClientLog)) {
        if (Test-Log $Log "Fatal error|LogDAWorldPopulator: Error") { throw "errors in $Log" }
    }
    if (Test-Log $ServerLog "UNetConnection::Close|ChIndex == 0\. Closing connection") { throw "the server dropped the client" }
    Write-Host "  ok    both still running after $HoldSeconds s"
} catch {
    $Failure = $_.Exception.Message
} finally {
    foreach ($Proc in $Started) {
        if (-not $Proc.HasExited) { Stop-Process -Id $Proc.Id -Force -ErrorAction SilentlyContinue }
    }
}

Write-Host "  logs  $ServerLog"
Write-Host "        $ClientLog"
if ($Failure) {
    Write-Host "[DarkAge smoke] FAILED: $Failure"
    foreach ($Log in @($ServerLog, $ClientLog)) {
        if (Test-Path $Log) {
            Select-String -Path $Log -Pattern "Fatal|Error:|LogNet: Warning|NetworkFailure|Outdated" |
                Select-Object -Last 10 | ForEach-Object { Write-Host "    $($_.Line)" }
        }
    }
    exit 1
}
Write-Host "[DarkAge smoke] PASSED"
exit 0
