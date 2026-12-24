# Builds, cooks and stages the headless DAServer (and, with -WithClient, the matching DAClient).
# Needs an Unreal Engine built from source. See Docs/Dedicated-Server.md.
param(
    [Parameter(Mandatory = $true)]
    [string]$EngineDir,
    [string[]]$Maps = @("Lvl_SunderedReach"),
    [ValidateSet("Development", "Test", "Shipping")]
    [string]$Configuration = "Development",
    [switch]$WithClient
)

. (Join-Path $PSScriptRoot "server-common.ps1")

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ProjectFile = Join-Path $ProjectRoot "DA.uproject"
$RunUAT = Join-Path $EngineDir "Engine\Build\BatchFiles\RunUAT.bat"

if (-not (Test-Path $RunUAT)) {
    Write-Error "RunUAT.bat not found: $RunUAT"
    exit 1
}
if (Test-DAInstalledEngine $EngineDir) {
    Write-Error "$EngineDir is a launcher engine, which cannot build Server or Client targets. Use a source-built engine (Docs/Dedicated-Server.md), or run host-server.ps1 without -UseStandaloneServer."
    exit 1
}

$CookMaps = ($Maps | ForEach-Object { Resolve-DAMap $_ }) -join "+"
$ArchiveDir = Get-DAPackageDir $ProjectRoot

$UATArgs = @(
    "BuildCookRun",
    "-project=$ProjectFile",
    "-noP4", "-utf8output", "-unattended",
    "-platform=Win64",
    "-server", "-serverplatform=Win64", "-serverconfig=$Configuration",
    "-build", "-cook", "-map=$CookMaps", "-stage", "-pak",
    "-archive", "-archivedirectory=$ArchiveDir"
)
if ($WithClient) {
    $UATArgs += @("-client", "-clientconfig=$Configuration")
} else {
    $UATArgs += "-noclient"
}

Write-Host "[DarkAge] Packaging DAServer ($Configuration), maps: $CookMaps"
& $RunUAT @UATArgs
if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }

$Kinds = @("Server")
if ($WithClient) { $Kinds += "Client" }
foreach ($Kind in $Kinds) {
    $Exe = Get-DAPackagedExe $ProjectRoot $Kind
    if (-not (Test-Path $Exe)) {
        Write-Error "Packaging reported success but $Exe is missing."
        exit 1
    }
    Write-Host "[DarkAge] Ready: $Exe"
}
