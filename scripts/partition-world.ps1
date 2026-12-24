# Turns Lvl_SunderedReach into a level that streams in chunks, with simple stand-ins for far scenery (Docs/TDD/17-World-Streaming.md).
# Close the editor and commit the map first: git is the way back. Build the project first too.
#   Split    cuts the scenery into chunks                       (editor window opens and closes by itself)
#   Convert  Unreal's own World Partition converter, in place
#   Settings writes chunk sizes, ranges and distant layers      (editor window opens and closes by itself)
#   Distant  builds the distant scenery (HLODs)
# Run it again with -StartAt to repeat only the later parts. It stops at the first part that fails.
param(
    [ValidateSet("Split", "Convert", "Settings", "Distant")]
    [string]$StartAt = "Split",
    [string]$EngineDir = "D:\Game Engines\UE_5.9",
    # Go on although some scenery's meshes are not on this machine. That scenery is then gone from the map.
    [switch]$AllowMissingMeshes
)

$ErrorActionPreference = "Stop"
$ProjectRoot = Split-Path -Parent $PSScriptRoot
$ProjectFile = Join-Path $ProjectRoot "DA.uproject"
$MapPath = "/Game/DarkAge/Maps/Lvl_SunderedReach"
$MapFile = Join-Path $ProjectRoot "Content\DarkAge\Maps\Lvl_SunderedReach.umap"
$ConvertIni = Join-Path $ProjectRoot "Content\DarkAge\Maps\Lvl_SunderedReach.ini"
$Binaries = Join-Path $EngineDir "Engine\Binaries\Win64"
$ResultDir = Join-Path $ProjectRoot "Saved\WorldPartition"
$Parts = @("Split", "Convert", "Settings", "Distant")
$First = [array]::IndexOf($Parts, $StartAt)

function Stop-WithMessage([string]$Message) {
    Write-Host "FAILED: $Message" -ForegroundColor Red
    exit 1
}

function Invoke-Unreal([string]$Exe, [string[]]$Arguments) {
    $Process = Start-Process -FilePath (Join-Path $Binaries $Exe) -ArgumentList (@("`"$ProjectFile`"") + $Arguments) -Wait -PassThru
    return $Process.ExitCode
}

function Invoke-EditorStep([string]$Step) {
    $Marker = Join-Path $ResultDir "$Step.ok"
    if (Test-Path $Marker) { Remove-Item $Marker }
    # Unreal's "py" command cannot take a path with spaces, and this project's path has one.
    $ScriptDir = Join-Path $env:PUBLIC "DAScripts"
    New-Item -ItemType Directory -Force -Path $ScriptDir | Out-Null
    Copy-Item (Join-Path $PSScriptRoot "editor\partition_world.py") $ScriptDir -Force
    $ScriptPath = (Join-Path $ScriptDir "partition_world.py").Replace("\", "/")
    $env:DA_PARTITION_STEP = $Step
    $env:DA_PARTITION_ALLOW_MISSING = if ($AllowMissingMeshes) { "1" } else { "0" }
    Invoke-Unreal "UnrealEditor.exe" @("-ExecCmds=`"py $ScriptPath`"", "-nosplash") | Out-Null
    if (-not (Test-Path $Marker)) { Stop-WithMessage "$Step. Look for 'World: FAILED' in Saved\Logs\DA.log." }
}

if (Get-Process -Name "UnrealEditor", "UnrealEditor-Cmd" -ErrorAction SilentlyContinue) {
    Stop-WithMessage "close the Unreal editor first."
}
if (-not (Test-Path $MapFile)) { Stop-WithMessage "not found: $MapFile" }
if ($StartAt -eq "Split") {
    $Changed = & git -C $ProjectRoot status --porcelain -- "Content/DarkAge/Maps/Lvl_SunderedReach.umap"
    if ($LASTEXITCODE -ne 0) { Stop-WithMessage "git could not read the project's state." }
    if ($Changed) { Stop-WithMessage "commit Lvl_SunderedReach.umap first, so there is a way back." }
}
# Git LFS marks maps read-only until they are locked, and Unreal then refuses to save them.
Set-ItemProperty -Path $MapFile -Name IsReadOnly -Value $false

for ($Index = $First; $Index -lt $Parts.Count; $Index++) {
    $Part = $Parts[$Index]
    Write-Host "== $Part" -ForegroundColor Cyan
    switch ($Part) {
        "Split" { Invoke-EditorStep "split" }
        "Convert" {
            $HadIni = Test-Path $ConvertIni
            $Code = Invoke-Unreal "UnrealEditor-Cmd.exe" @("-run=WorldPartitionConvertCommandlet", $MapPath, "-AllowCommandletRendering", "-unattended", "-nosplash")
            # The converter writes its options beside the map. They are only for converting again.
            if (-not $HadIni -and (Test-Path $ConvertIni)) { Remove-Item $ConvertIni }
            if ($Code -ne 0) {
                Stop-WithMessage "Convert ended with code $Code. Unreal also reports a failure for unrelated logged errors: if Saved\Logs\DA.log shows the conversion finished, go on with -StartAt Settings, which checks it."
            }
        }
        "Settings" { Invoke-EditorStep "settings" }
        "Distant" {
            $Code = Invoke-Unreal "UnrealEditor-Cmd.exe" @("-run=WorldPartitionBuilderCommandlet", $MapPath, "-Builder=WorldPartitionHLODsBuilder", "-AllowCommandletRendering", "-unattended", "-nosplash")
            if ($Code -ne 0) { Stop-WithMessage "Distant ended with code $Code. See Saved\Logs\DA.log, then run again with -StartAt Distant." }
        }
    }
}

Write-Host "Done. Play the map, then commit Content/DarkAge/Maps, Content/__ExternalActors__/DarkAge/Maps/Lvl_SunderedReach and" -ForegroundColor Green
Write-Host "Content/__ExternalObjects__/DarkAge/Maps/Lvl_SunderedReach together." -ForegroundColor Green
