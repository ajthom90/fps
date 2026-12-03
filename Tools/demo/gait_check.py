#!/usr/bin/env python3
"""Reads what Tools/demo/gait.txt left in Saved/Demo: lays each strip of frames out as one picture
and measures the stride from the trace in gait.log.

    Tools/demo/run.sh gait -benchmark -fps=45
    ~/.venvs/sgart/bin/python Tools/demo/gait_check.py Saved/Demo docs/maps/tidewall/shots/figure-2

Per stretch of steady movement it prints the speed, the steps a second, how long a foot stayed
down, the furthest a planted foot's toe moved between two frames (the stride is built so that this
is zero), and the range of the drawn head's offset from where it is when standing. The pictures
need Pillow; the numbers need nothing.
"""
import glob
import os
import re
import sys


def trace(log):
    rows = []
    for line in open(log, errors="replace"):
        if "DEMO trace" in line:
            rows.append({k: float(v) for k, v in re.findall(r"(\w+)=(-?[\d.]+)", line)})
    return rows


def measure(rows):
    standing = [r for r in rows if r["speed"] < 1 and r.get("station", 0) == 0 and r["ground"] == 1 and r["t"] > 1.5]
    if not standing:
        print("no standing frames in the trace")
        return
    head0 = (standing[-1]["headX"], standing[-1]["headZ"])
    print(f"standing head offset: x {head0[0]:.1f} cm, z {head0[1]:.1f} cm")
    # Stretches of steady movement: speed within 5% of the stretch's first frame.
    stretches, cur = [], []
    for r in rows:
        if r["speed"] > 100 and r["ground"] == 1 and (not cur or abs(r["speed"] - cur[0]["speed"]) < 0.05 * cur[0]["speed"]):
            cur.append(r)
        else:
            if len(cur) > 20:
                stretches.append(cur)
            cur = []
    if len(cur) > 20:
        stretches.append(cur)
    print(f"{'speed cm/s':>10} {'frames':>6} {'steps/s':>8} {'foot down s':>11} {'toe slip cm':>11} {'head dx cm':>12} {'head dz cm':>12}")
    for st in stretches:
        plants, slip, down = [], 0.0, []
        for side in "LR":
            since = None
            for a, b in zip(st, st[1:]):
                pa, pb = a[f"foot{side}"] == 1, b[f"foot{side}"] == 1
                if pb and not pa:
                    plants.append(b["t"])
                    since = b["t"]
                if pa and pb:
                    slip = max(slip, ((a[f"toe{side}x"] - b[f"toe{side}x"]) ** 2 + (a[f"toe{side}y"] - b[f"toe{side}y"]) ** 2) ** 0.5)
                if pa and not pb and since is not None:
                    down.append(a["t"] - since)
        # Steps a second from the time between one foot coming down and the next (the median: counting
        # steps over the stretch is out by up to a step, half a step a second on these short ones).
        plants.sort()
        gaps = sorted(b - a for a, b in zip(plants, plants[1:]))
        cadence = 1.0 / gaps[len(gaps) // 2] if gaps else 0.0
        dx = [r["headX"] - head0[0] for r in st]
        dz = [r["headZ"] - head0[1] for r in st]
        print(f"{st[0]['speed']:10.0f} {len(st):6d} {cadence:8.2f} {(sum(down) / len(down) if down else 0):11.3f} {slip:11.3f} "
              f"{min(dx):+5.1f}..{max(dx):+5.1f} {min(dz):+5.1f}..{max(dz):+5.1f}")
    hauling = [r for r in rows if r.get("station", 0) == 1]
    if hauling:
        dx = [r["headX"] - head0[0] for r in hauling]
        dz = [r["headZ"] - head0[1] for r in hauling]
        print(f"at the chain ({len(hauling)} frames): head dx {min(dx):+.1f}..{max(dx):+.1f} cm, dz {min(dz):+.1f}..{max(dz):+.1f} cm")


def strips(src, dest):
    from PIL import Image
    os.makedirs(dest, exist_ok=True)
    names = sorted({re.match(r"gait-(\w+)-\d\d\.png", os.path.basename(f)).group(1) for f in glob.glob(os.path.join(src, "gait-*-[0-9][0-9].png"))})
    for name in names:
        files = sorted(glob.glob(os.path.join(src, f"gait-{name}-[0-9][0-9].png")))
        # The figure is in the middle of each frame: keep a tall slice of it.
        cells = []
        for f in files:
            im = Image.open(f).convert("RGB")
            w, h = im.size
            cells.append(im.crop((w // 2 - h // 5, h // 8, w // 2 + h // 5, h)).resize((240, 524)))
        per_row = 8
        sheet = Image.new("RGB", (240 * per_row, 524 * ((len(cells) + per_row - 1) // per_row)))
        for i, c in enumerate(cells):
            sheet.paste(c, ((i % per_row) * 240, (i // per_row) * 524))
        out = os.path.join(dest, f"gait-strip-{name}.jpg")
        sheet.save(out, quality=88)
        print(out, len(cells), "frames")
    for f in sorted(glob.glob(os.path.join(src, "station-third-person-*.png")) + glob.glob(os.path.join(src, "gait-standing.png"))):
        out = os.path.join(dest, os.path.basename(f)[:-4] + ".jpg")
        Image.open(f).convert("RGB").save(out, quality=88)
        print(out)


if __name__ == "__main__":
    src = sys.argv[1] if len(sys.argv) > 1 else "Saved/Demo"
    measure(trace(os.path.join(src, "gait.log")))
    if len(sys.argv) > 2:
        strips(src, sys.argv[2])
