param(
    [string]$EngineDir = "D:\Game Engines\UE_5.9",
    [string]$Filter = "DA.",
    [switch]$SkipBuild
)

$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ProjectFile = Join-Path $ProjectRoot "DA.uproject"

if (-not $SkipBuild) {
    $BuildBat = Join-Path $EngineDir "Engine\Build\BatchFiles\Build.bat"
    & $BuildBat DAEditor Win64 Development "-Project=$ProjectFile" -WaitMutex -NoHotReload
    if ($LASTEXITCODE -ne 0) { exit $LASTEXITCODE }
}

$CmdExe = Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe"
# An empty engine map: the tests build their own worlds, and the startup map is the whole 8 km world.
& $CmdExe "$ProjectFile" /Engine/Maps/Entry -ExecCmds="Automation RunTests $Filter;Quit" -unattended -nopause -nosplash -NullRHI -nosound -stdout -TestExit="Automation Test Queue Empty"
exit $LASTEXITCODE
