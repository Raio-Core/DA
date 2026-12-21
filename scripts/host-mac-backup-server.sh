#!/usr/bin/env bash
set -euo pipefail

# 24/7 Mac Backup Server for DarkAge.
# Uses standalone packaged DA.app if present; otherwise falls back to UE 5.9 UnrealEditor-Cmd.
MAP="${1:-Lvl_SunderedReach}"
PORT="${2:-7777}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
LOG_DIR="$PROJECT_ROOT/Saved/Logs"
mkdir -p "$LOG_DIR"

APP_BIN="$(find "$PROJECT_ROOT/Saved/Release/Mac" -maxdepth 5 -path "*/DA.app/Contents/MacOS/DA" -type f 2>/dev/null | head -n 1 || true)"

if [[ -n "$APP_BIN" && -x "$APP_BIN" ]]; then
  echo "[DarkAge Mac Backup Server] Using standalone binary: $APP_BIN (Map=$MAP Port=$PORT)"
  while true; do
    STAMP="$(date +%Y%m%d_%H%M%S)"
    LOG_FILE="$LOG_DIR/MacBackupServer_${MAP}_${STAMP}.log"
    echo "[$STAMP] Starting standalone Mac server -> $LOG_FILE"
    set +e
    "$APP_BIN" "$MAP" -server -log -port="$PORT" -unattended -NullRHI -nosound -abslog="$LOG_FILE"
    EXIT_CODE=$?
    set -e
    echo "[$(date +%Y%m%d_%H%M%S)] Server exited ($EXIT_CODE). Restarting in 5s..."
    sleep 5
  done
else
  echo "[DarkAge Mac Backup Server] Standalone DA.app not built yet; falling back to host-server.sh"
  exec "$SCRIPT_DIR/host-server.sh" "$MAP" "$PORT"
fi
