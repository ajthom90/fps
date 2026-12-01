#!/usr/bin/env bash
# Summarises a netcheck run directory (see netcheck-mac.sh).
set -euo pipefail
RUN="$1"
S="$RUN/server.log"
shot() { grep " SHOT " "$S" || true; }
count() { shot | grep -c -- "$1" || true; }
shots=$(shot | wc -l | tr -d ' ')
accepted=$(count "verdict=Accepted ")
clamped=$(count "verdict=AcceptedClamped ")
rejected=$(shot | { grep -v "verdict=Accepted" || true; } | sed -n 's/.*verdict=\([A-Za-z]*\).*/\1/p' | sort | uniq -c | awk '{printf "%s%s=%s", (NR>1?" ":""), $2, $1}')
hits=$(count " hit=1")
unrewound=$(count "unrewoundHit=1")
predicted=$(count "predicted=1")
predicted_hit=$(shot | grep "predicted=1" | grep -c " hit=1" || true)
kills=$(grep -c "KILL victim" "$S" || true)
overrun=$(shot | grep "predicted=1" | grep " hit=0" | grep -c "targetDead=1" || true)
mispredicted=$(shot | grep "predicted=1" | grep " hit=0" | grep "targetDead=0" | grep -c "verdict=Accepted " || true)
echo "server: shots received=$shots accepted=$accepted acceptedClamped=$clamped rejected: ${rejected:-none}"
echo "server: hits=$hits (same shots tested without rewind: $unrewound) kills=$kills"
echo "server: client-predicted hits=$predicted, confirmed by server=$predicted_hit"
echo "server: unconfirmed predicted hits: $overrun on a target the server had already killed, $mispredicted other (accepted, unclamped)"
shot | sed -n 's/.*rewindMs=\([0-9.]*\).*/\1/p' | sort -n | awk '{a[NR]=$1} END {if (NR) printf "server: rewindMs min=%s median=%s max=%s\n", a[1], a[int((NR+1)/2)], a[NR]}'
shot | sed -n 's/.*seenErrCm=\([0-9.]*\) .*/\1/p' | sort -n | awk '{a[NR]=$1; s+=$1} END {if (NR) printf "server: |rewound - drawn| hitbox error cm: n=%d median=%s p95=%s max=%s mean=%.2f\n", NR, a[int((NR+1)/2)], a[int(NR*0.95+0.5)], a[NR], s/NR}'
# Server tick rate from the SERVERFRAMES lines (one per sg.Server.FrameStatsInterval window; see SGServerFrameStats).
{ grep "SERVERFRAMES" "$S" || true; } | sed -n 's/.*hz=\([0-9.]*\).*frameMs mean=[0-9.]* max=\([0-9.]*\).*slowFrames=\([0-9]*\)\/.*/\1 \2 \3/p' \
  | sort -n | awk '{h[NR]=$1; if ($2>m) m=$2; s+=$3} END {if (NR) printf "server: tick Hz per SERVERFRAMES window: n=%d min=%s median=%s max=%s; worst frame %.2f ms; slow frames (>1.5 periods) %d\n", NR, h[1], h[int((NR+1)/2)], h[NR], m, s}'
for c in clientA clientB; do
  ignored=$(grep -c "could not resolve the new relative movement base" "$RUN/$c.log" || true)
  echo "$c: ignored server corrections=$ignored $(grep CLIENTSTATS "$RUN/$c.log" | tail -1 | sed 's/.*CLIENTSTATS //; s/ at=.*//')"
done
