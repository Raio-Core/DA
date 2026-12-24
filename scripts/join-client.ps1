param(
    [string]$Server = "127.0.0.1",
    [int]$Port = 7777,
    [string]$EngineDir = "D:\Game Engines\UE_5.9",
    [int]$ResX = 1280,
    [int]$ResY = 720
)

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ProjectFile = Join-Path $ProjectRoot "DA.uproject"
$EditorExe = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor.exe"

if (-not (Test-Path $EditorExe)) {
    Write-Error "UnrealEditor.exe not found at: $EditorExe"
    exit 1
}

$ConnectTarget = "${Server}:${Port}"
Write-Host "[DarkAge Debug Client] Connecting to $ConnectTarget (${ResX}x${ResY})..."
& $EditorExe "$ProjectFile" $ConnectTarget -game -windowed -ResX=$ResX -ResY=$ResY -log
