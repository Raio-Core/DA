param(
    [string]$EngineDir = "D:\Game Engines\UE_5.9",
    [string]$Server = "127.0.0.1:7777",
    [int]$StreamerPort = 8888,
    [int]$HttpPort = 8080,
    [int]$ResX = 1280,
    [int]$ResY = 720
)

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ProjectFile = Join-Path $ProjectRoot "DA.uproject"
$PSWebServers = Join-Path $EngineDir "Engine\Plugins\Media\PixelStreaming2\Resources\WebServers"
$SignallingDir = Join-Path $PSWebServers "SignallingWebServer"
$GetServersBat = Join-Path $PSWebServers "get_ps_servers.bat"

if (-not (Test-Path $SignallingDir)) {
    if (Test-Path $GetServersBat) {
        Write-Host "[PixelStreaming] Downloading UE 5.9 SignallingWebServer..."
        Push-Location $PSWebServers
        & $GetServersBat
        Pop-Location
    } else {
        Write-Error "get_ps_servers.bat not found at $GetServersBat"
        exit 1
    }
}

$RunLocal = Get-ChildItem -Path $SignallingDir -Recurse -Filter "run_local.bat" -ErrorAction SilentlyContinue | Select-Object -First 1
if ($RunLocal) {
    Write-Host "[PixelStreaming] Starting SignallingWebServer (HTTP :$HttpPort, Streamer :$StreamerPort)..."
    Start-Process -FilePath $RunLocal.FullName -WorkingDirectory $RunLocal.DirectoryName -ArgumentList "--HttpPort=$HttpPort", "--StreamerPort=$StreamerPort"
    Start-Sleep -Seconds 3
}

$PackagedExe = Join-Path $ProjectRoot "Saved\Release\Win64\DA.exe"
$EditorExe = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor.exe"
if (Test-Path $PackagedExe) {
    Write-Host "[PixelStreaming] Launching packaged DA.exe -> ws://127.0.0.1:$StreamerPort"
    & $PackagedExe $Server -RenderOffScreen -AudioMixer -PixelStreamingURL="ws://127.0.0.1:$StreamerPort" -ResX=$ResX -ResY=$ResY
} else {
    Write-Host "[PixelStreaming] Launching UnrealEditor.exe -game -> ws://127.0.0.1:$StreamerPort"
    & $EditorExe "$ProjectFile" $Server -game -RenderOffScreen -AudioMixer -PixelStreamingURL="ws://127.0.0.1:$StreamerPort" -ResX=$ResX -ResY=$ResY
}
