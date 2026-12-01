#!/usr/bin/env bash
# Local netcode check: one dedicated server and two scripted clients on this Mac.
# Client A strafes, client B aims at what it draws and fires. Logs land in Saved/NetCheck/<run>/.
#
# Usage: Tools/netcheck-mac.sh [seconds=60] [lag_ms_each_way=50] [lagcomp=1] [mode=editor|cooked]
#   editor: runs uncooked through UnrealEditor (-server / -game)
#   cooked: runs the staged StormglassServer / StormglassClient from Saved/StagedBuilds
set -euo pipefail

SECONDS_TO_RUN="${1:-60}"
LAG_MS="${2:-50}"
LAGCOMP="${3:-1}"
MODE="${4:-editor}"
UE="${UE:-$HOME/UnrealEngine}"
ROOT="$(cd "$(dirname "$0")/.." && pwd)"
PROJECT="$ROOT/Stormglass.uproject"
RUN="$ROOT/Saved/NetCheck/$(date +%Y%m%d-%H%M%S)-lag${LAG_MS}-lc${LAGCOMP}-${MODE}"
mkdir -p "$RUN"

COMMON=(-log -NoSound -nosplash -unattended -nopause)
SERVER_CMDS="sg.LagComp.Enabled ${LAGCOMP}"
CLIENT_WINDOW=(-windowed -ResX=1280 -ResY=720)
if [[ "$LAG_MS" -gt 0 ]]; then
  # Net PktLag delays outgoing packets on that side, so the round trip is about 2 x LAG_MS.
  SERVER_CMDS="${SERVER_CMDS},Net PktLag=${LAG_MS}"
  LAG_CMD=",Net PktLag=${LAG_MS}"
else
  LAG_CMD=""
fi

if [[ "$MODE" == "editor" ]]; then
  BIN="$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
  SERVER=("$UE/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PROJECT" /Engine/Maps/Entry -server -port=7777)
  CLIENT=("$BIN" "$PROJECT" 127.0.0.1:7777 -game)
else
  STAGE="$ROOT/Saved/StagedBuilds"
  SERVER=("$STAGE/MacServer/StormglassServer.app/Contents/MacOS/StormglassServer" /Engine/Maps/Entry -port=7777)
  CLIENT=("$STAGE/MacClient/StormglassClient.app/Contents/MacOS/StormglassClient" 127.0.0.1:7777)
fi

"${SERVER[@]}" "${COMMON[@]}" -ExecCmds="${SERVER_CMDS}" -abslog="$RUN/server.log" >/dev/null 2>&1 &
SERVER_PID=$!
sleep 12
"${CLIENT[@]}" "${COMMON[@]}" "${CLIENT_WINDOW[@]}" -WinX=0 -WinY=40 \
  -ExecCmds="sg.Bot.Strafe 1,sg.Debug.ScreenshotInterval ${SHOT_INTERVAL:-10}${LAG_CMD}" -abslog="$RUN/clientA.log" >/dev/null 2>&1 &
A_PID=$!
sleep 6
"${CLIENT[@]}" "${COMMON[@]}" "${CLIENT_WINDOW[@]}" -WinX=1300 -WinY=40 \
  -ExecCmds="sg.Bot.Fire 1,sg.Debug.ScreenshotInterval ${SHOT_INTERVAL:-10}${LAG_CMD}" -abslog="$RUN/clientB.log" >/dev/null 2>&1 &
B_PID=$!

sleep "$SECONDS_TO_RUN"
kill "$B_PID" "$A_PID" 2>/dev/null || true
sleep 2
kill "$SERVER_PID" 2>/dev/null || true
wait 2>/dev/null || true

echo "Logs: $RUN"
"$ROOT/Tools/netcheck-summary.sh" "$RUN"
