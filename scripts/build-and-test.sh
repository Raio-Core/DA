#!/usr/bin/env bash
set -euo pipefail

ENGINE_DIR="${UE_ENGINE_DIR:-/Users/Shared/Epic Games/UE_5.9}"
FILTER="${1:-DA.}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_FILE="$PROJECT_ROOT/DA.uproject"

"$ENGINE_DIR/Engine/Build/BatchFiles/Mac/Build.sh" DAEditor Mac Development "-Project=$PROJECT_FILE" -WaitMutex -NoHotReload
"$ENGINE_DIR/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PROJECT_FILE" -ExecCmds="Automation RunTests ${FILTER};Quit" -unattended -nopause -nosplash -NullRHI -nosound -stdout -TestExit="Automation Test Queue Empty"
