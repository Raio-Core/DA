# One-command local setup for DA Framework
# Prerequisites: Unreal Engine 5.9 installed, Visual Studio 2022 17.8+, Git LFS
# Run: powershell -ExecutionPolicy Bypass -File scripts/setup.ps1

param(
    [Parameter(Mandatory=$false)]
    [string]$UeRoot = $env:UE_ROOT,

    [Parameter(Mandatory=$false)]
    [switch]$SkipLfsPull
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

Write-Host "=== DA Framework Setup ===" -ForegroundColor Cyan

# --- Validate UE root ---
if (-not $UeRoot) {
    Write-Error "UE_ROOT environment variable is not set. Set it to your Unreal Engine 5.9 install path (e.g. D:\Game Engines\UE_5.9) and re-run."
    exit 1
}

$ueRoot = Resolve-Path $UeRoot -ErrorAction Stop
Write-Host "Using UE root: $ueRoot" -ForegroundColor Green

$generateProjectFiles = Join-Path $ueRoot "Engine\Build\BatchFiles\GenerateProjectFiles.bat"
if (Test-Path $generateProjectFiles) {
    $hasGenerateProjectFiles = $true
} else {
    $hasGenerateProjectFiles = $false
    Write-Host "GenerateProjectFiles.bat not found in UE 5.9. You will need to generate project files manually:" -ForegroundColor Yellow
    Write-Host "  Right-click DA.uproject in Windows Explorer → 'Generate Visual Studio project files'" -ForegroundColor Gray
    Write-Host "  OR open DA.uproject in the Unreal Editor" -ForegroundColor Gray
}

# --- Validate .NET SDK ---
try {
    $dotnetVersion = dotnet --version 2>$null
    Write-Host ".NET SDK version: $dotnetVersion" -ForegroundColor Green
} catch {
    Write-Error ".NET 8.0 SDK is required for UnrealBuildTool. Install from https://dotnet.microsoft.com/"
    exit 1
}

# --- Install Git LFS if needed ---
try {
    git lfs version | Out-Null
    Write-Host "Git LFS is installed." -ForegroundColor Green
} catch {
    Write-Host "Git LFS not found. Installing via Chocolatey..." -ForegroundColor Yellow
    choco install git-lfs -y
    git lfs install
}

# --- Pull LFS assets ---
if (-not $SkipLfsPull) {
    Write-Host "Pulling Git LFS assets..." -ForegroundColor Cyan
    git lfs pull
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

# --- Generate Visual Studio project files ---
$uproject = Resolve-Path "DA.uproject"
if ($hasGenerateProjectFiles) {
    Write-Host "Generating Visual Studio project files for $uproject..." -ForegroundColor Cyan
    & $generateProjectFiles "$uproject"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
} else {
    Write-Host "Skipping project file generation (GenerateProjectFiles.bat not available in this UE 5.9 install)." -ForegroundColor Yellow
    Write-Host "Please right-click DA.uproject → 'Generate Visual Studio project files' before opening in VS." -ForegroundColor Gray
}

Write-Host "=== Setup complete ===" -ForegroundColor Green
Write-Host "Next steps:" -ForegroundColor Cyan
Write-Host "  1. Open DA.sln in Visual Studio 2022"
Write-Host "  2. Set configuration: Development Editor, Platform: Win64"
Write-Host "  3. Build: Ctrl+Shift+B"
Write-Host "  4. Or run: .\scripts\build-and-test.ps1"
