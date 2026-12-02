#!/usr/bin/env bash
# Local netcode check: one dedicated server and two scripted clients on this Mac.
# Client A strafes, client B aims at what it draws and fires. Logs land in Saved/NetCheck/<run>/.
#
# Usage: Tools/netcheck-mac.sh [seconds=60] [lag_ms_each_way=50] [lagcomp=1] [mode=editor|cooked]
#   env PKT_LOSS=<percent> and PKT_JITTER=<ms> add loss and lag variance on both sides;
#   env SHOT_INTERVAL=<s> sets client screenshot spacing (default 10).
#   env CLIENT_MAX_FPS=<n> caps client frame rate (default 120, both modes);
#   env SERVER_PREFIX="<cmd> <args>" runs the server under a wrapper command;
#   env SERVER_ARGS="<args>" adds server command-line arguments (e.g. -NoLatencyCriticalTimers);
#   env SERVER_CMDS_EXTRA="<cmd>,<cmd>" adds server console commands (e.g. sg.Server.TickPacer 0);
#   env CLIENT_A_CMDS / CLIENT_B_CMDS="<cmd>,<cmd>" add console commands on that client (e.g. sg.Bot.Aim 2);
#   env CLIENT_A_BOT / CLIENT_B_BOT replace the test-bot command (default sg.Bot.Strafe 1 / sg.Bot.Fire 1);
#     set one to "" to leave that client to a script (e.g. CLIENT_A_CMDS="sg.Debug.Script $PWD/Tools/demo/x.txt");
#   env KILL_A_AFTER=<s> kills client A (kill -9: a player dropping out) that many seconds after client B
#     starts, or KILL_A_WHEN="<grep -E pattern>" once that appears in the server log (plus KILL_A_DELAY s);
#   env CLIENT_C_AFTER=<s> / CLIENT_C_WHEN="<pattern>" (plus CLIENT_C_DELAY s) start a third client the same
#     way (a late join), with CLIENT_C_CMDS="<cmd>,<cmd>" as its console commands (no test bot);
#   env CLIENT_SOUND=1 runs the clients with sound;
#   env MAP=<long package name> picks the server map (default /Engine/Maps/Entry, the test range;
#   /Game/Maps/Tidewall is the Tidewall graybox).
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
RUN="$ROOT/Saved/NetCheck/$(date +%Y%m%d-%H%M%S)-lag${LAG_MS}-j${PKT_JITTER:-0}-loss${PKT_LOSS:-0}-lc${LAGCOMP}-${MODE}"
mkdir -p "$RUN"

COMMON=(-log -NoSound -nosplash -unattended -nopause)
CLIENT_COMMON=("${COMMON[@]}")
if [[ "${CLIENT_SOUND:-0}" == 1 ]]; then CLIENT_COMMON=(-log -nosplash -unattended -nopause); fi
A_BOT="${CLIENT_A_BOT-sg.Bot.Strafe 1}"
B_BOT="${CLIENT_B_BOT-sg.Bot.Fire 1}"
SERVER_CMDS="sg.LagComp.Enabled ${LAGCOMP}${SERVER_CMDS_EXTRA:+,${SERVER_CMDS_EXTRA}}"
CLIENT_WINDOW=(-windowed -ResX=1280 -ResY=720)
LAG_CMD=""
if [[ "$LAG_MS" -gt 0 ]]; then
  # Net PktLag delays outgoing packets on that side, so the round trip is about 2 x LAG_MS.
  LAG_CMD="${LAG_CMD},Net PktLag=${LAG_MS}"
  if [[ "${PKT_JITTER:-0}" -gt 0 ]]; then LAG_CMD="${LAG_CMD},Net PktLagVariance=${PKT_JITTER}"; fi
fi
if [[ "${PKT_LOSS:-0}" -gt 0 ]]; then LAG_CMD="${LAG_CMD},Net PktLoss=${PKT_LOSS}"; fi
SERVER_CMDS="${SERVER_CMDS}${LAG_CMD}"

if [[ "$MODE" == "editor" ]]; then
  BIN="$UE/Engine/Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor"
  SERVER=("$UE/Engine/Binaries/Mac/UnrealEditor-Cmd" "$PROJECT" "${MAP:-/Engine/Maps/Entry}" -server -port=7777)
  CLIENT=("$BIN" "$PROJECT" 127.0.0.1:7777 -game)
else
  STAGE="$ROOT/Saved/StagedBuilds"
  SERVER=("$STAGE/MacServer/StormglassServer.app/Contents/MacOS/StormglassServer" "${MAP:-/Engine/Maps/Entry}" -port=7777)
  CLIENT=("$STAGE/MacClient/StormglassClient.app/Contents/MacOS/StormglassClient" 127.0.0.1:7777)
fi

PIDS=()
cleanup() { if [[ ${#PIDS[@]} -gt 0 ]]; then kill "${PIDS[@]}" 2>/dev/null || true; fi; }
trap cleanup EXIT INT TERM

if pgrep -f -- "-port=7777" >/dev/null; then
  echo "Something is already running with -port=7777; stop it first." >&2
  exit 1
fi

# The editor writes its log with -abslog; cooked Mac builds ignore -abslog, so they log to stdout.
launch() {  # launch <log name> <command...>
  local name="$1"; shift
  if [[ "$MODE" == "editor" ]]; then
    "$@" -abslog="$RUN/$name.log" >/dev/null 2>&1 &
  else
    "$@" -stdout -FullStdOutLogOutput >"$RUN/$name.log" 2>&1 &
  fi
}

launch server ${SERVER_PREFIX:-} "${SERVER[@]}" "${COMMON[@]}" ${SERVER_ARGS:-} -ExecCmds="${SERVER_CMDS}"
SERVER_PID=$!; PIDS+=("$SERVER_PID")
sleep 12
launch clientA "${CLIENT[@]}" "${CLIENT_COMMON[@]}" "${CLIENT_WINDOW[@]}" -WinX=0 -WinY=40 \
  -ExecCmds="t.MaxFPS ${CLIENT_MAX_FPS:-120}${A_BOT:+,${A_BOT}},sg.Debug.ScreenshotInterval ${SHOT_INTERVAL:-10}${CLIENT_A_CMDS:+,${CLIENT_A_CMDS}}${LAG_CMD}"
A_PID=$!; PIDS+=("$A_PID")
sleep 6
launch clientB "${CLIENT[@]}" "${CLIENT_COMMON[@]}" "${CLIENT_WINDOW[@]}" -WinX=1300 -WinY=40 \
  -ExecCmds="t.MaxFPS ${CLIENT_MAX_FPS:-120}${B_BOT:+,${B_BOT}},sg.Debug.ScreenshotInterval ${SHOT_INTERVAL:-10}${CLIENT_B_CMDS:+,${CLIENT_B_CMDS}}${LAG_CMD}"
B_PID=$!; PIDS+=("$B_PID")

# Optional events, timed from client B's start or set off by a server log line: A drops out, a third
# client joins. Polled every half second.
C_PID=""
START=$(date +%s)
due() {  # due <after seconds> <when pattern> <delay seconds> <name>: prints 1 once the event is due
  local after="$1" when="$2" delay="${3:-0}" name="$4" now; now=$(date +%s)
  if [[ -n "$after" && $((now - START)) -ge "$after" ]]; then echo 1; return; fi
  if [[ -n "$when" ]]; then
    local seen="SEEN_$name"
    if [[ -z "${!seen:-}" ]] && grep -Eq -- "$when" "$RUN/server.log" 2>/dev/null; then printf -v "$seen" '%s' "$now"; fi
    if [[ -n "${!seen:-}" ]] && awk -v n="$now" -v s="${!seen}" -v d="$delay" 'BEGIN{exit !(n - s >= d)}'; then echo 1; fi
  fi
}
KILL_PENDING=$([[ -n "${KILL_A_AFTER:-}${KILL_A_WHEN:-}" ]] && echo 1 || true)
C_PENDING=$([[ -n "${CLIENT_C_AFTER:-}${CLIENT_C_WHEN:-}" ]] && echo 1 || true)
while [[ $(( $(date +%s) - START )) -lt "$SECONDS_TO_RUN" ]]; do
  if [[ -n "$KILL_PENDING" && -n "$(due "${KILL_A_AFTER:-}" "${KILL_A_WHEN:-}" "${KILL_A_DELAY:-0}" killA)" ]]; then
    kill -9 "$A_PID" 2>/dev/null || true
    echo "client A killed at $(date +%H:%M:%S)"
    KILL_PENDING=""
  fi
  if [[ -n "$C_PENDING" && -n "$(due "${CLIENT_C_AFTER:-}" "${CLIENT_C_WHEN:-}" "${CLIENT_C_DELAY:-0}" startC)" ]]; then
    launch clientC "${CLIENT[@]}" "${CLIENT_COMMON[@]}" "${CLIENT_WINDOW[@]}" -WinX=650 -WinY=400 \
      -ExecCmds="t.MaxFPS ${CLIENT_MAX_FPS:-120}${CLIENT_C_CMDS:+,${CLIENT_C_CMDS}}${LAG_CMD}"
    C_PID=$!; PIDS+=("$C_PID")
    echo "client C started at $(date +%H:%M:%S)"
    C_PENDING=""
  fi
  sleep 0.5
done
kill "$B_PID" "$A_PID" ${C_PID} 2>/dev/null || true
sleep 2
kill "$SERVER_PID" 2>/dev/null || true
wait 2>/dev/null || true

echo "Logs: $RUN"
"$ROOT/Tools/netcheck-summary.sh" "$RUN"
