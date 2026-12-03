#!/usr/bin/env python3
"""Does the sea shimmer at the horizon? Reads the frames of Tools/demo/run.sh sea (six frames 2/45 s
apart from two places) and prints, for bands of rows below the horizon, how much a pixel changes
between neighbouring frames (8-bit display values), next to the same for the sky just above it,
which holds still and so is the noise floor. Optionally saves the first frame of each place and an
enlarged strip of the horizon from two neighbouring frames, as JPEGs.

    ~/.venvs/sgart/bin/python Tools/demo/sea_check.py Saved/Demo [out-dir]
"""
import os
import sys

import numpy as np
from PIL import Image

BANDS = [("sky, 10-40 px above", -40, -10), ("0-6 px below", 0, 6), ("6-20 px", 6, 20),
         ("20-60 px", 20, 60), ("60-160 px", 60, 160), ("160-400 px", 160, 400)]


def grey(path):
    return np.asarray(Image.open(path).convert("L")).astype(np.float64)


def main():
    src = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else None
    # Per place: the columns that show open sea and sky (as fractions of the width) and how many rows
    # below the horizon stay on the water. From the Dock a wall fills the left of the frame, the tower
    # and the rifle the right, and the Dock's edge is 190 rows under the horizon.
    for place, c0, c1, depth in (("deck", 0.04, 0.34, 400), ("dock", 0.51, 0.64, 140)):
        frames = [grey(os.path.join(src, "sea-%s-%d.png" % (place, i))) for i in range(6)]
        h, w = frames[0].shape
        x0, x1 = int(w * c0), int(w * c1)
        # The horizon is the sharpest edge in the middle band of rows (both views are within 2 degrees of
        # level); clouds above and the wall or dock edge below are left out of the search.
        top = int(h * 0.35)
        column = frames[0][top: int(h * 0.6), x0:x1].mean(axis=1)
        horizon = top + int(np.argmax(np.abs(np.diff(column)))) + 1
        print("%s: horizon at row %d of %d" % (place, horizon, h))
        for name, a, b in BANDS:
            if a >= depth:
                continue
            r0, r1 = horizon + a, min(horizon + b, horizon + depth)
            d = np.concatenate([np.abs(frames[i + 1][r0:r1, x0:x1] - frames[i][r0:r1, x0:x1]).ravel() for i in range(5)])
            print("  %-22s mean %.2f  99th pct %.1f  max %.0f  (of 255)" % (name, d.mean(), np.percentile(d, 99), d.max()))
        if out:
            os.makedirs(out, exist_ok=True)
            first = Image.open(os.path.join(src, "sea-%s-0.png" % place)).convert("RGB")
            first.save(os.path.join(out, "sea-%s.jpg" % place), quality=88)
            strip = Image.new("RGB", (1920, 2 * 360 + 8), (255, 255, 255))
            for i in range(2):
                im = Image.open(os.path.join(src, "sea-%s-%d.png" % (place, i))).convert("RGB")
                crop = im.crop((x0, horizon - 30, x0 + 480, horizon + 60)) if x1 - x0 >= 480 else im.crop((x0, horizon - 30, x1, horizon + 60)).resize((1920, 360), Image.NEAREST)
                strip.paste(crop, (0, i * 368))
            strip.save(os.path.join(out, "sea-%s-horizon-x4.jpg" % place), quality=88)


if __name__ == "__main__":
    main()
