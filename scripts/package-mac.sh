#!/usr/bin/env bash
set -euo pipefail

# Build a standalone macOS DA.app bundle (for testing without Unreal Editor open and backup server hosting).
ENGINE_DIR="${UE_ENGINE_DIR:-/Users/Shared/Epic Games/UE_5.9}"
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PROJECT_ROOT="$(cd "$SCRIPT_DIR/.." && pwd)"
PROJECT_FILE="$PROJECT_ROOT/DA.uproject"
ARCHIVE_DIR="$PROJECT_ROOT/Saved/Release/Mac"
UAT="$ENGINE_DIR/Engine/Build/BatchFiles/RunUAT.sh"

if [[ ! -x "$UAT" ]]; then
  echo "UE 5.9 RunUAT.sh not found at: $UAT"
  echo "Install Unreal Engine 5.9 + Xcode on this Mac, or set UE_ENGINE_DIR=/path/to/UE_5.9"
  exit 1
fi

mkdir -p "$ARCHIVE_DIR"

echo "[DarkAge Mac Package] Building standalone DA.app -> $ARCHIVE_DIR"
"$UAT" BuildCookRun \
  -project="$PROJECT_FILE" \
  -noP4 \
  -platform=Mac \
  -clientconfig=Development \
  -cook \
  -allmaps \
  -build \
  -stage \
  -pak \
  -archive \
  -archivedirectory="$ARCHIVE_DIR"

APP_PATH="$(find "$ARCHIVE_DIR" -maxdepth 3 -name "DA.app" -type d | head -n 1)"
if [[ -z "$APP_PATH" ]]; then
  echo "Build succeeded but DA.app was not found under $ARCHIVE_DIR"
  exit 1
fi

ZIP_OUT="$ARCHIVE_DIR/DarkAge-Mac.zip"
rm -f "$ZIP_OUT"
ditto -c -k --sequesterRsrc --keepParent "$APP_PATH" "$ZIP_OUT"
echo "[DarkAge Mac Package] Ready: $APP_PATH"
echo "[DarkAge Mac Package] Archive: $ZIP_OUT"
