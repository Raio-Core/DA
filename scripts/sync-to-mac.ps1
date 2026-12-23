param(
    [string]$MacHost = "192.168.1.143",
    [string]$MacUser = "raioix",
    [string]$RemoteDaDir = "/Volumes/Data/Windows/Workspace/DA"
)

$ErrorActionPreference = "Stop"
$RepoRoot = (Resolve-Path (Join-Path $PSScriptRoot "..")).Path

Write-Host "[Sync -> Mac] Target: ${MacUser}@${MacHost}:${RemoteDaDir}" -ForegroundColor Cyan

# Ensure remote directory exists and pull latest master or copy Source/Config/scripts.
scp -r `
    (Join-Path $RepoRoot "Source") `
    (Join-Path $RepoRoot "Config") `
    (Join-Path $RepoRoot "scripts") `
    (Join-Path $RepoRoot "DA.uproject") `
    "${MacUser}@${MacHost}:${RemoteDaDir}/"

Write-Host ""
Write-Host "[Sync -> Mac] Done! On the MacBook Pro, run:" -ForegroundColor Green
Write-Host "  cd $RemoteDaDir && chmod +x scripts/*.sh"
Write-Host "  ./scripts/package-mac.sh                 # Builds standalone DA.app + DarkAge-Mac.zip"
Write-Host "  ./scripts/host-mac-backup-server.sh      # Runs 24/7 Mac backup server on port 7777"
Write-Host "  open Saved/Release/Mac/Mac/DA.app        # Launches standalone Mac game client for testing"
