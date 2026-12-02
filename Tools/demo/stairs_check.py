#!/usr/bin/env python3
"""Compares where the player's feet were (DEMO trace lines from Tools/demo/stairs.txt) with the
steps that are drawn. Stairs collide as a smooth ramp and are drawn as treads (blockout.py,
add_stair_details), so on a stair the feet are a little above or below the tread under them.

  python3 Tools/demo/stairs_check.py Saved/Demo/stairs.log
"""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
RISER = 0.18   # as in blockout.py


def main(log):
    data = json.load(open(os.path.join(ROOT, "Content", "Data", "Blockout", "Tidewall.json")))
    stairs = [b for b in data["boxes"] if b.get("hidden") and "ramp" in b]
    rows = {}
    for line in open(log, errors="replace"):
        if "DEMO trace" not in line:
            continue
        v = dict(m.groups() for m in re.finditer(r"(\w+)=(-?[\d.]+)", line))
        if v.get("ground") != "1":
            continue
        x, y, feet = float(v["x"]) / 100, float(v["y"]) / 100, float(v["feetZ"]) / 100
        for b in stairs:
            if not (b["x"] <= x <= b["x"] + b["w"] and b["y"] <= y <= b["y"] + b["h"]):
                continue
            rise = b["ramp"]["rise"]
            along_x, up = rise.endswith("x"), rise.startswith("+")
            run = b["w"] if along_x else b["h"]
            start = b["x"] if along_x else b["y"]
            lo = ((x if along_x else y) - start) if up else (start + run - (x if along_x else y))
            height = b["z1"] - b["z0"]
            if not (b["z0"] - 0.3 <= feet <= b["z1"] + 0.3):
                continue   # another flight above or below this one
            n = max(1, round(height / RISER))
            tread = b["z0"] + (min(n - 1, int(lo / (run / n))) + 0.5) * height / n
            ramp = b["z0"] + height * lo / run
            key = (b["x"], b["y"], b["z0"], b["z1"], rise, n)
            rows.setdefault(key, []).append((feet - ramp, feet - tread))
    print("stair (x, y, z0, z1, rise, steps): samples; feet above the collision ramp; feet above the drawn tread (cm)")
    worst_sink = worst_float = 0.0
    for key, samples in sorted(rows.items()):
        r = [s[0] * 100 for s in samples]
        t = [s[1] * 100 for s in samples]
        worst_sink, worst_float = min(worst_sink, min(t)), max(worst_float, max(t))
        print(f"{key}: n={len(samples)}; ramp {min(r):+.1f}..{max(r):+.1f}; tread {min(t):+.1f}..{max(t):+.1f} (mean {sum(t) / len(t):+.1f})")
    print(f"worst: feet {-worst_sink:.1f} cm below a tread top, {worst_float:.1f} cm above one")


if __name__ == "__main__":
    main(sys.argv[1])
