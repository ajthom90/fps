#!/usr/bin/env bash
# Photographs every menu screen with nobody at the keyboard (sg.UI.Tour, docs/MENUS.md):
# the main menu and its settings tabs, then the pause menu over Tidewall.
# Screenshots go to Saved/Demo/menu_main_*.png and menu_pause_*.png, logs to Saved/Demo/menus-*.log.
#   Tools/demo/menus.sh [extra UnrealEditor arguments]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
UE="${UE_ROOT:-$HOME/UnrealEngine}"
BIN="$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
mkdir -p "$ROOT/Saved/Demo"
COMMON=(-game -windowed -ResX=1920 -ResY=1080 -nosplash -unattended -NoSound -stdout -FullStdOutLogOutput "-dpcvars=sg.UI.Tour=2")
# No map: the front end.
"$BIN" "$ROOT/Stormglass.uproject" "${COMMON[@]}" "$@" > "$ROOT/Saved/Demo/menus-main.log" 2>&1 || true
"$BIN" "$ROOT/Stormglass.uproject" /Game/Maps/Tidewall "${COMMON[@]}" "$@" > "$ROOT/Saved/Demo/menus-pause.log" 2>&1 || true
grep -h "MENUTOUR" "$ROOT/Saved/Demo/menus-main.log" "$ROOT/Saved/Demo/menus-pause.log"
