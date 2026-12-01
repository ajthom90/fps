#!/usr/bin/env bash
# Summarises a netcheck run directory (see netcheck-mac.sh).
set -euo pipefail
RUN="$1"
S="$RUN/server.log"
shots=$(grep -c " SHOT " "$S" || true)
accepted=$(grep " SHOT " "$S" | grep -c "verdict=Accepted" || true)
clamped=$(grep -c "verdict=AcceptedClamped" "$S" || true)
rejected=$(grep -c "view time Rejected" "$S" || true)
hits=$(grep " SHOT " "$S" | grep -c " hit=1" || true)
unrewound=$(grep " SHOT " "$S" | grep -c "unrewoundHit=1" || true)
predicted=$(grep " SHOT " "$S" | grep -c "predicted=1" || true)
predicted_hit=$(grep " SHOT " "$S" | grep "predicted=1" | grep -c " hit=1" || true)
kills=$(grep -c "KILL victim" "$S" || true)
overrun=$(grep " SHOT " "$S" | grep "predicted=1" | grep " hit=0" | grep -c "targetDead=1" || true)
mispredicted=$(grep " SHOT " "$S" | grep "predicted=1" | grep " hit=0" | grep "targetDead=0" | grep -c "verdict=Accepted " || true)
echo "server: shots=$shots accepted=$accepted clamped=$clamped rejectedViewTime=$rejected"
echo "server: hits=$hits (same shots without rewind would hit: $unrewound) kills=$kills"
echo "server: client-predicted hits=$predicted, confirmed by server=$predicted_hit"
echo "server: unconfirmed predicted hits: $overrun on a target the server had already killed, $mispredicted other (unclamped)"
grep " SHOT " "$S" | sed -n 's/.*rewindMs=\([0-9.]*\).*/\1/p' | sort -n | awk '{a[NR]=$1} END {if (NR) printf "server: rewindMs min=%s median=%s max=%s\n", a[1], a[int((NR+1)/2)], a[NR]}'
grep " SHOT " "$S" | sed -n 's/.*seenErrCm=\([0-9.]*\) .*/\1/p' | sort -n | awk '{a[NR]=$1; s+=$1} END {if (NR) printf "server: |rewound - drawn| hitbox error cm: n=%d median=%s p95=%s max=%s mean=%.2f\n", NR, a[int((NR+1)/2)], a[int(NR*0.95+0.5)], a[NR], s/NR}'
for c in clientA clientB; do
  echo "$c: $(grep CLIENTSTATS "$RUN/$c.log" | tail -1 | sed 's/.*CLIENTSTATS //')"
done
