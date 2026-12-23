# Shared by host-server.ps1, package-server.ps1 and smoke-server.ps1. Dot-source it; it does nothing by itself.

# Short map names only resolve while the editor's asset files are on disk. A cooked server needs the full path.
$DAMaps = @{
    "Lvl_ThirdPerson"   = "/Game/ThirdPerson/Lvl_ThirdPerson"
    "Lvl_SunderedReach" = "/Game/DarkAge/Maps/Lvl_SunderedReach"
    "Lvl_Hollow"        = "/Game/DarkAge/Maps/Lvl_Hollow"
}

function Resolve-DAMap([string]$Map) {
    if ($Map.StartsWith("/")) { return $Map }
    if ($DAMaps.ContainsKey($Map)) { return $DAMaps[$Map] }
    throw "Unknown map '$Map'. Use one of: $($DAMaps.Keys -join ', '), or a full /Game/... path."
}

# Where package-server.ps1 puts its output.
function Get-DAPackageDir([string]$ProjectRoot) {
    return Join-Path (Join-Path (Join-Path $ProjectRoot "Saved") "Packages") "Win64"
}

# The packaged executable, $Kind is "Server" or "Client". This is the real program, not the small starter at the top of
# the package, so stopping its process stops the game.
function Get-DAPackagedExe([string]$ProjectRoot, [string]$Kind) {
    $Path = Get-DAPackageDir $ProjectRoot
    foreach ($Part in @("Windows$Kind", "DA", "Binaries", "Win64", "DA$Kind.exe")) { $Path = Join-Path $Path $Part }
    return $Path
}

# The launcher's engine carries this marker file; an engine built from source does not.
function Test-DAInstalledEngine([string]$EngineDir) {
    return Test-Path (Join-Path (Join-Path (Join-Path $EngineDir "Engine") "Build") "InstalledBuild.txt")
}
