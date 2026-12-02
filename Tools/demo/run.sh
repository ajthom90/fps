#!/usr/bin/env bash
# Plays a test script (Tools/demo/<name>.txt) in a standalone game on Tidewall and saves its
# screenshots to Saved/Demo and the log to Saved/Demo/<name>.log. See README.md here.
#   Tools/demo/run.sh <name> [extra UnrealEditor arguments]
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
UE="${UE_ROOT:-$HOME/UnrealEngine}"
NAME="$1"; shift
mkdir -p "$ROOT/Saved/Demo"
"$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor" "$ROOT/Stormglass.uproject" /Game/Maps/Tidewall \
  -game -windowed -ResX=1920 -ResY=1080 -nosplash -unattended -NoSound -stdout -FullStdOutLogOutput \
  "-dpcvars=sg.Debug.Script=$ROOT/Tools/demo/$NAME.txt" "$@" > "$ROOT/Saved/Demo/$NAME.log" 2>&1 || true
grep -c "DEMO" "$ROOT/Saved/Demo/$NAME.log"
