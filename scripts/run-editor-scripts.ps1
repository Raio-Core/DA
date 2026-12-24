# Runs all editor Python scripts headlessly for world/content generation.
# The editor must be CLOSED when running these scripts.
#
# Run: powershell -ExecutionPolicy Bypass -File scripts/run-editor-scripts.ps1
#
# Scripts run in order:
#   1. gen_heightmap.py         - generates terrain heightmap
#   2. build_sundered_reach.py  - builds the Sundered Reach level
#   3. place_settlements.py     - places settlement grey-boxes
#   4. build_ui_theme.py        - builds UI theme assets
#   5. build_hollow_level.py    - builds the combat test level
#   6. place_wildlife.py        - places wildlife actors
#   7. place_gate_in_test_map.py- places level gate

param(
    [Parameter(Mandatory=$false)]
    [string]$UeRoot = $env:UE_ROOT,

    [Parameter(Mandatory=$false)]
    [string]$Project = "DA.uproject",

    [Parameter(Mandatory=$false)]
    [switch]$SkipIfEditorRunning
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

Write-Host "=== DA Editor Script Runner ===" -ForegroundColor Cyan

if (-not $UeRoot) {
    Write-Error "UE_ROOT environment variable is not set."
    exit 1
}
$ueRoot = Resolve-Path $UeRoot -ErrorAction Stop
$editorCmd = Join-Path $ueRoot "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"

if (-not (Test-Path $editorCmd)) {
    Write-Error "UnrealEditor-Cmd.exe not found at $editorCmd"
    exit 1
}

$project = Resolve-Path $Project -ErrorAction Stop
$scriptDir = Resolve-Path "scripts/editor" -ErrorAction Stop

# Ordered list of editor scripts to run
$scripts = @(
    "gen_heightmap.py",
    "build_sundered_reach.py",
    "place_settlements.py",
    "build_ui_theme.py",
    "build_hollow_level.py",
    "place_wildlife.py",
    "place_gate_in_test_map.py"
)

foreach ($script in $scripts) {
    $scriptPath = Join-Path $scriptDir $script

    if (-not (Test-Path $scriptPath)) {
        Write-Host "[SKIP] $script not found, skipping." -ForegroundColor Yellow
        continue
    }

    Write-Host "[RUN] $script" -ForegroundColor Cyan

    # Editor must be closed for these scripts; run headless
    & $editorCmd "$project" `
        -run=pythonscript `
        -script="$scriptPath" `
        -unattended -nopause -nosplash -NullRHI -nosound -stdout

    if ($LASTEXITCODE -ne 0) {
        Write-Error "Script $script failed with exit code $LASTEXITCODE."
        exit $LASTEXITCODE
    }

    Write-Host "[OK] $script completed successfully." -ForegroundColor Green
}

Write-Host "=== All editor scripts completed ===" -ForegroundColor Green
