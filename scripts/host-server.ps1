param(
    [string]$Map = "Lvl_SunderedReach",
    [int]$Port = 7777,
    [string]$EngineDir = "D:\Game Engines\UE_5.9",
    [switch]$UseStandaloneServer,
    [switch]$Once
)

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ProjectFile = Join-Path $ProjectRoot "DA.uproject"
$LogDir = Join-Path $ProjectRoot "Saved\Logs"
New-Item -ItemType Directory -Force -Path $LogDir | Out-Null

$ServerExe = if ($UseStandaloneServer) {
    Join-Path $ProjectRoot "Binaries\Win64\DAServer.exe"
} else {
    Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
}

if (-not (Test-Path $ServerExe)) {
    Write-Error "Server binary not found: $ServerExe"
    exit 1
}

Write-Host "[DarkAge 24/7 Server] Map=$Map Port=$Port Binary=$ServerExe"

while ($true) {
    $Stamp = Get-Date -Format "yyyyMMdd_HHmmss"
    $LogFile = Join-Path $LogDir "Server_${Map}_${Stamp}.log"
    $Args = if ($UseStandaloneServer) {
        @($Map, "-log", "-port=$Port", "-unattended", "-NullRHI", "-nosound", "-abslog=$LogFile")
    } else {
        @("`"$ProjectFile`"", $Map, "-server", "-log", "-port=$Port", "-unattended", "-NullRHI", "-nosound", "-abslog=$LogFile")
    }

    Write-Host "[$Stamp] Starting DarkAge dedicated server -> $LogFile"
    $Proc = Start-Process -FilePath $ServerExe -ArgumentList $Args -Wait -PassThru -NoNewWindow
    Write-Host "[$(Get-Date -Format 'yyyyMMdd_HHmmss')] Server exited with code $($Proc.ExitCode)."

    if ($Once) {
        exit $Proc.ExitCode
    }
    Write-Host "Restarting in 5 seconds (Ctrl+C to stop)..."
    Start-Sleep -Seconds 5
}
