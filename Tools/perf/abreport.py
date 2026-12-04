#!/usr/bin/env python3
"""A/B table for a bench.py ab run: each variant against the mean of the BASE segments either side of it.
abreport.py RUN_DIR [--md]"""
import sys, os, statistics as st
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import analyze
d = sys.argv[1]
meta, segs = analyze.run(d)
bases = [(i, s) for i, s in enumerate(segs) if s['name'] == 'BASE']
bavg = [s['avg'] for _, s in bases]
noise = max(bavg) - min(bavg)
print(f"# {os.path.basename(d.rstrip('/'))} host={meta['host']} res={meta['res']}  BASE segments: " + " ".join(f"{x:.2f}" for x in bavg) + f"  (spread {noise:.2f} ms, sd {st.pstdev(bavg):.2f})")
md = '--md' in sys.argv
if md:
    print("| Change | Frame ms | Saved ms | Saved % | fps | 1% low ms | GPU passes that moved (ms) |\n|---|---|---|---|---|---|---|")
for i, s in enumerate(segs):
    if s['name'] == 'BASE':
        continue
    prev = [b for j, b in bases if j < i][-1]
    nxt = [b for j, b in bases if j > i]
    ref = [prev] + nxt[:1]
    b = st.mean(x['avg'] for x in ref)
    blow = st.mean(x['low1'] for x in ref)
    saved = b - s['avg']
    moved = []
    keys = set(s['gpu']) | set(prev['gpu'])
    for k in keys:
        dv = s['gpu'].get(k, 0) - st.mean(x['gpu'].get(k, 0) for x in ref)
        if abs(dv) >= 0.25:
            moved.append((dv, k))
    mv = ", ".join(f"{k} {dv:+.1f}" for dv, k in sorted(moved))
    flag = "" if abs(saved) > max(0.3, 1.5 * noise) else " (within noise)"
    if md:
        print(f"| {s['name']} | {s['avg']:.1f} | {saved:+.1f}{flag} | {100*saved/b:+.0f}% | {s['fps']:.0f} | {s['low1']:.1f} | {mv} |")
    else:
        print(f"{s['name']:22} {s['avg']:6.2f} ms  saved {saved:+6.2f} ({100*saved/b:+5.1f}%){flag:15} fps {s['fps']:5.1f}  1%low {s['low1']:6.1f} (base {blow:.1f})  GT {s.get('GameThreadTime',0):.2f} | {mv}")
