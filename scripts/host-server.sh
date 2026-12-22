#!/usr/bin/env bash
set -euo pipefail

MAP="${1:-Lvl_SunderedReach}"
PORT="${2:-7777}"
ENGINE_DIR="${UE_ENGINE_DIR:-/Users/Shared/Epic Games/UE_5.9}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_FILE="$PROJECT_ROOT/DA.uproject"
LOG_DIR="$PROJECT_ROOT/Saved/Logs"
mkdir -p "$LOG_DIR"

EDITOR_CMD="$ENGINE_DIR/Engine/Binaries/Mac/UnrealEditor-Cmd"
if [[ ! -x "$EDITOR_CMD" ]]; then
  echo "UnrealEditor-Cmd not found at: $EDITOR_CMD"
  echo "Set UE_ENGINE_DIR to your UE 5.9 installation path."
  exit 1
fi

echo "[DarkAge 24/7 Server] Map=$MAP Port=$PORT Binary=$EDITOR_CMD"

while true; do
  STAMP="$(date +%Y%m%d_%H%M%S)"
  LOG_FILE="$LOG_DIR/Server_${MAP}_${STAMP}.log"
  echo "[$STAMP] Starting DarkAge dedicated server -> $LOG_FILE"
  set +e
  "$EDITOR_CMD" "$PROJECT_FILE" "$MAP" -server -log -port="$PORT" -unattended -NullRHI -nosound -abslog="$LOG_FILE"
  EXIT_CODE=$?
  set -e
  echo "[$(date +%Y%m%d_%H%M%S)] Server exited with code $EXIT_CODE. Restarting in 5s (Ctrl+C to stop)..."
  sleep 5
done
