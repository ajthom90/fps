#!/usr/bin/env python3
"""Does rain hide a player? Reads the frames of Tools/demo/rain.txt (Saved/Demo/rain-*.png): the same
figure from the same fixed camera with rain on and off, five frames each, at 30 m and 55 m.

For every frame it measures how far the figure stands out from what is round it: the mean distance in
RGB between each pixel of the figure's box (0.6 m by 1.8 m at the centre of the frame, where the
camera points) and the mean colour of a surround three times as wide, as a share of full scale. It
prints the weakest frame of each state, and the share of the figure's pixels that rain changes by
more than 4% of full scale. With an output folder it also saves enlarged crops, dry beside the
weakest rain frame.

    ~/.venvs/sgart/bin/python Tools/demo/rain_check.py [Saved/Demo] [crops-out-dir]

Needs numpy and Pillow.
"""
import math
import os
import sys

import numpy as np
from PIL import Image

SRC = sys.argv[1] if len(sys.argv) > 1 else "Saved/Demo"
OUT = sys.argv[2] if len(sys.argv) > 2 else None
CASES = [("30m", 30.0, 95.0), ("55m", 55.0, 95.0), ("55m-aimed", 55.0, 62.0)]
FRAMES = 5


def lum(path):
    """The frame as float RGB, 0-1."""
    return np.asarray(Image.open(path).convert("RGB"), dtype=np.float32) / 255.0


def boxes(width, height, dist, fov):
    px_per_m = (width / 2) / (dist * math.tan(math.radians(fov / 2)))
    cx, cy = width // 2, height // 2
    fw, fh = max(2, round(0.6 * px_per_m / 2)), max(3, round(1.8 * px_per_m / 2))
    return (cx - fw, cy - fh, cx + fw, cy + fh), (cx - 3 * fw, cy - fh - fw, cx + 3 * fw, cy + fh + fw), px_per_m


def contrast(img, fig, sur):
    f = img[fig[1]:fig[3], fig[0]:fig[2]]
    s = img[sur[1]:sur[3], sur[0]:sur[2]]
    mask = np.ones(s.shape[:2], bool)
    mask[fig[1] - sur[1]:fig[3] - sur[1], fig[0] - sur[0]:fig[2] - sur[0]] = False
    around = s[mask].mean(axis=0)
    return float(np.linalg.norm(f - around, axis=2).mean())


def main():
    worst_ratio = 1e9
    for (tag, dist, fov) in CASES:
        on = [lum(os.path.join(SRC, f"rain-{tag}-on-{i}.png")) for i in range(1, FRAMES + 1)]
        off = [lum(os.path.join(SRC, f"rain-{tag}-off-{i}.png")) for i in range(1, FRAMES + 1)]
        h, w = on[0].shape[:2]
        fig, sur, ppm = boxes(w, h, dist, fov)
        c_on = [contrast(i, fig, sur) for i in on]
        c_off = [contrast(i, fig, sur) for i in off]
        dry = np.mean(off, axis=0)
        crop = lambda i: i[fig[1]:fig[3], fig[0]:fig[2]]
        changed = [float((np.abs(crop(i) - crop(dry)).max(axis=2) > 0.04).mean()) for i in on]
        noise = [float((np.abs(crop(i) - crop(dry)).max(axis=2) > 0.04).mean()) for i in off]
        ratio = min(c_on) / max(min(c_off), 1e-6)
        worst_ratio = min(worst_ratio, ratio)
        print(f"{tag}: figure {fig[2] - fig[0]}x{fig[3] - fig[1]} px ({ppm:.1f} px/m)")
        print(f"  contrast, rain off: min {min(c_off):.3f} mean {np.mean(c_off):.3f}")
        print(f"  contrast, rain on:  min {min(c_on):.3f} mean {np.mean(c_on):.3f}  (weakest rain frame / weakest dry frame = {ratio:.2f})")
        print(f"  figure pixels changed by more than 4%: rain on, worst frame {max(changed) * 100:.1f}% (dry frames differ among themselves by up to {max(noise) * 100:.1f}%)")
        if OUT:
            os.makedirs(OUT, exist_ok=True)
            worst = int(np.argmin(c_on)) + 1
            half = (sur[2] - sur[0])
            box = (w // 2 - half, h // 2 - half * 9 // 16, w // 2 + half, h // 2 + half * 9 // 16)
            tiles = [Image.open(os.path.join(SRC, f"rain-{tag}-{state}.png")).convert("RGB").crop(box).resize((960, 540), Image.LANCZOS)
                     for state in ("off-1", f"on-{worst}")]
            sheet = Image.new("RGB", (1920, 540))
            sheet.paste(tiles[0], (0, 0))
            sheet.paste(tiles[1], (960, 0))
            sheet.save(os.path.join(OUT, f"visibility-{tag}-dry-vs-rain-crop.jpg"), quality=88)
    print(f"weakest rain-to-dry contrast ratio over all cases: {worst_ratio:.2f}")


if __name__ == "__main__":
    main()
