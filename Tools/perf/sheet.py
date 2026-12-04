#!/usr/bin/env python3
"""Side-by-side comparison sheets from the screenshots of bench.py runs (needs Pillow).

  sheet.py OUT_DIR "Label=RUN_DIR" "Label=RUN_DIR" ... [--views basin,sea,crane,hall] [--height 720] [--stats]
One JPEG per view: the same view from each run, left to right, labelled. --stats also prints the
mean brightness of each still and of its top and bottom thirds (sky against ground).
"""
import os, sys
from PIL import Image, ImageDraw, ImageFont, ImageStat


def font(size):
    for p in ("/System/Library/Fonts/Helvetica.ttc", "/System/Library/Fonts/SFNS.ttf"):
        try:
            return ImageFont.truetype(p, size)
        except OSError:
            pass
    return ImageFont.load_default()


def main():
    args = [a for a in sys.argv[1:] if not a.startswith("--")]
    opt = {sys.argv[i][2:]: sys.argv[i + 1] for i in range(1, len(sys.argv) - 1) if sys.argv[i].startswith("--") and sys.argv[i] != "--stats"}
    args = [a for a in args if a not in opt.values()]
    out, runs = args[0], [a.split("=", 1) for a in args[1:]]
    views = opt.get("views", "basin,sea,crane,hall").split(",")
    h = int(opt.get("height", 720))
    os.makedirs(out, exist_ok=True)
    f = font(h // 26)
    for v in views:
        tiles = []
        for label, d in runs:
            p = os.path.join(os.path.expanduser(d), "shots", f"before-{v}.png")
            if not os.path.exists(p):
                print(f"missing {p}", file=sys.stderr); continue
            im = Image.open(p).convert("RGB")
            if "--stats" in sys.argv:
                g = im.convert("L"); w0, h0 = g.size
                m = lambda box: ImageStat.Stat(g.crop(box)).mean[0]
                print(f"{v:6} {label:28} mean {m((0, 0, w0, h0)):6.1f}  top third {m((0, 0, w0, h0 // 3)):6.1f}  bottom third {m((0, 2 * h0 // 3, w0, h0)):6.1f}")
            im = im.resize((round(im.width * h / im.height), h), Image.LANCZOS)
            d2 = ImageDraw.Draw(im)
            box = d2.textbbox((0, 0), label, font=f)
            d2.rectangle((0, h - box[3] - 24, box[2] + 28, h), fill=(0, 0, 0))
            d2.text((14, h - box[3] - 14), label, font=f, fill=(255, 255, 255))
            tiles.append(im)
        if not tiles:
            continue
        sheet = Image.new("RGB", (sum(t.width for t in tiles) + 6 * (len(tiles) - 1), h), (255, 255, 255))
        x = 0
        for t in tiles:
            sheet.paste(t, (x, 0)); x += t.width + 6
        sheet.save(os.path.join(out, f"{v}.jpg"), quality=88)
        print(os.path.join(out, f"{v}.jpg"), sheet.size)


if __name__ == "__main__":
    main()
