param(
    [string]$EngineDir = "D:\Game Engines\UE_5.9",
    [switch]$PackageWin64,
    [string]$Notes = "Stage 1 Combat, Day/Night & Weather Driver, World Clock HUD, 43-Site World Populator, Town Bank Vaults (427/427 UE 5.9 Tests)"
)

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ProjectFile = Join-Path $ProjectRoot "DA.uproject"
$Commit = (git -C $ProjectRoot rev-parse --short HEAD).Trim()
$Version = "0.2.$Commit"

$StageDir = Join-Path $ProjectRoot "Saved\Release"
New-Item -ItemType Directory -Force -Path $StageDir | Out-Null

$PackageUrl = ""
if ($PackageWin64) {
    $RunUAT = Join-Path $EngineDir "Engine\Build\BatchFiles\RunUAT.bat"
    $ArchiveDir = Join-Path $StageDir "Win64"
    & $RunUAT BuildCookRun "-project=$ProjectFile" -noP4 -platform=Win64 -clientconfig=Development -cook -allmaps -build -stage -pak -archive "-archivedirectory=$ArchiveDir"
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
    $ClientZip = Join-Path $StageDir "DarkAge-Win64.zip"
    if (Test-Path $ClientZip) { Remove-Item $ClientZip -Force }
    Compress-Archive -Path (Join-Path $ArchiveDir "Windows\*") -DestinationPath $ClientZip
    $PackageUrl = "https://raiocore.raioix.com/downloads/darkage/DarkAge-Win64.zip"
}

$LauncherZip = Join-Path $StageDir "DarkAge-Launcher.zip"
if (Test-Path $LauncherZip) { Remove-Item $LauncherZip -Force }
Compress-Archive -Path @(
    (Join-Path $PSScriptRoot "DarkAge-Launcher.ps1"),
    (Join-Path $PSScriptRoot "Start-DarkAge-Launcher.bat")
) -DestinationPath $LauncherZip

$Manifest = @{
    game = "DarkAge (DA)"
    version = $Version
    commit = $Commit
    updatedAt = (Get-Date).ToString("o")
    notes = $Notes
    launcherUrl = "https://raiocore.raioix.com/downloads/darkage/DarkAge-Launcher.zip"
    packageUrl = $PackageUrl
} | ConvertTo-Json -Depth 4

$Targets = @(
    "D:\Work Station\Websites\personal-site\public\downloads\darkage",
    "D:\Work Station\Websites\raiocore-studio\public\downloads\darkage"
)

foreach ($Dir in $Targets) {
    New-Item -ItemType Directory -Force -Path $Dir | Out-Null
    $Manifest | Set-Content -Path (Join-Path $Dir "version.json") -Encoding UTF8
    Copy-Item $LauncherZip -Destination (Join-Path $Dir "DarkAge-Launcher.zip") -Force
    if ($PackageWin64 -and (Test-Path (Join-Path $StageDir "DarkAge-Win64.zip"))) {
        Copy-Item (Join-Path $StageDir "DarkAge-Win64.zip") -Destination (Join-Path $Dir "DarkAge-Win64.zip") -Force
    }
    Write-Host "Published DarkAge release ($Version) -> $Dir"
}
