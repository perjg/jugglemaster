#!/bin/bash
# Builds the macOS app and opens it, quitting a copy that is already running so the new build starts.
set -euo pipefail
cd "$(dirname "$0")/.."

make build-mac

APP=build/dd/Build/Products/Debug/JuggleMaster.app
BUNDLE_ID=net.jugglemaster.JuggleMaster

if pgrep -f "$APP/Contents/MacOS/" > /dev/null; then
  osascript -e "tell application id \"$BUNDLE_ID\" to quit" || true
  while pgrep -f "$APP/Contents/MacOS/" > /dev/null; do sleep 0.2; done
fi
open "$APP"
