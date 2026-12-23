#!/usr/bin/env bash
set -euo pipefail

SERVER="${1:-127.0.0.1}"
PORT="${2:-7777}"
ENGINE_DIR="${UE_ENGINE_DIR:-/Users/Shared/Epic Games/UE_5.9}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_FILE="$PROJECT_ROOT/DA.uproject"
EDITOR_BIN="$ENGINE_DIR/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"

if [[ ! -x "$EDITOR_BIN" ]]; then
  echo "UnrealEditor binary not found at: $EDITOR_BIN"
  echo "Set UE_ENGINE_DIR to your UE 5.9 installation path."
  exit 1
fi

echo "[DarkAge Debug Client] Connecting to ${SERVER}:${PORT}..."
"$EDITOR_BIN" "$PROJECT_FILE" "${SERVER}:${PORT}" -game -windowed -ResX=1280 -ResY=720 -log
