# Installs purchased third-party content packs into Content/
# These packs are gitignored (licensed, not redistributable) and must be
# installed on each machine. Run once per workstation.
#
# Run: powershell -ExecutionPolicy Bypass -File scripts/install-content-packs.ps1

param(
    [Parameter(Mandatory=$false)]
    [string]$ContentRoot = "Content",

    [Parameter(Mandatory=$false)]
    [switch]$SkipDownload
)

$ErrorActionPreference = 'Stop'
$ProgressPreference = 'SilentlyContinue'

Write-Host "=== DA Content Pack Installer ===" -ForegroundColor Cyan

$contentRoot = Resolve-Path $ContentRoot -ErrorAction Stop

# List of content packs used by the project.
# Each entry: PackName, SourceUrl (or local path), DestinationFolder, LicenseNote
$packs = @(
    @{
        Name = "ROG_Modular_Assets"
        Source = "https://www.fab.com/listings/rog-modular-assets"
        Dest   = "ROG_Modular_Assets"
        License = "Purchased on Fab. Not redistributable."
    }
    @{
        Name = "AnimalVarietyPack"
        Source = "https://www.fab.com/listings/animal-variety-pack"
        Dest   = "AnimalVarietyPack"
        License = "Free on Fab. Not redistributable."
    }
    @{
        Name = "MCO_Mocap_Basics"
        Source = "https://www.fab.com/listings/mco-mocap-basics"
        Dest   = "MCO_Mocap_Basics"
        License = "Free on Fab. Not redistributable."
    }
    @{
        Name = "EasyBuildingSystem"
        Source = "https://www.fab.com/listings/easy-building-system"
        Dest   = "EasyBuildingSystem"
        License = "Purchased on Fab. Not redistributable."
    }
    @{
        Name = "Medieval_Kitchen_Accessories_01"
        Source = "https://www.fab.com/listings/medieval-kitchen-accessories-01"
        Dest   = "Medieval_Kitchen_Accesories_01"
        License = "Purchased on Fab. Not redistributable."
    }
    @{
        Name = "BasicRPGUIStarterKit"
        Source = "D:\Work Station\Projects\UE\BasicRPGUIStarterKit\Content\_rainstoryRPGUI"
        Dest   = "_rainstoryRPGUI"
        License = "Purchased on Fab (rainstory.games RPG UI Kit). Not redistributable."
    }
)

Write-Host "Content root: $contentRoot" -ForegroundColor Green
Write-Host "Found $($packs.Count) content pack(s) to install." -ForegroundColor Cyan

foreach ($pack in $packs) {
    $destPath = Join-Path $contentRoot $pack.Dest

    if (Test-Path $destPath) {
        Write-Host "  [SKIP] $($pack.Name) already exists at $destPath" -ForegroundColor Green
        continue
    }

    if ($SkipDownload) {
        Write-Host "  [SKIP] $($pack.Name) (-SkipDownload set). Download manually from: $($pack.Source)" -ForegroundColor Yellow
        continue
    }

    Write-Host "  [INFO] $($pack.Name) - $($pack.License)" -ForegroundColor Cyan
    Write-Host "  [INFO] Download from: $($pack.Source)" -ForegroundColor Cyan
    Write-Host "  [INFO] Extract to: $destPath" -ForegroundColor Cyan
    Write-Host "  [ACTION] Please download and extract manually, then re-run this script." -ForegroundColor Yellow
    break
}

Write-Host ""
Write-Host "=== Content pack setup complete ===" -ForegroundColor Green
Write-Host "Note: Packs under Content/ are gitignored per .gitignore." -ForegroundColor Gray
Write-Host "They will not be committed to the repository."
