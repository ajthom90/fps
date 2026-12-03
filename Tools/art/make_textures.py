#!/usr/bin/env python3
"""Generates Stormglass's own tiling PBR textures (no third-party art, so they can live in this repo).

Each surface gets three PNGs in Art/Textures:
    T_SG_<Name>_BC.png   base colour (sRGB); alpha = how much the material's Tint colours the pixel
    T_SG_<Name>_N.png    tangent-space normal (DirectX: green down, as Unreal expects)
    T_SG_<Name>_ORM.png  R ambient occlusion, G roughness, B metallic (linear)

Everything is built from FFT noise, so every texture tiles. Tools/Editor/make_materials.py imports them
and builds the materials. Run:

    python3 Tools/art/make_textures.py            # all
    python3 Tools/art/make_textures.py Concrete   # names containing "Concrete"

Needs numpy and Pillow. Output is deterministic (fixed seeds).
"""
import os
import sys

import numpy as np
from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
OUT = os.path.join(ROOT, "Art", "Textures")


# ---------------------------------------------------------------------------- noise helpers (all tile)
def freq(n):
    f = np.fft.fftfreq(n) * n
    fx, fy = np.meshgrid(f, f)
    return fx, fy


def fractal(n, seed, beta=2.0, lo=1.0, hi=None, aniso=(1.0, 1.0)):
    """1/f^beta noise in 0..1. lo/hi band-limit it in cycles per tile; aniso stretches it along x or y."""
    rng = np.random.default_rng(seed)
    fx, fy = freq(n)
    r = np.sqrt((fx * aniso[0]) ** 2 + (fy * aniso[1]) ** 2)
    amp = np.where(r > 0, 1.0 / np.maximum(r, 1e-6) ** (beta / 2.0), 0.0)
    amp[r < lo] = 0.0
    if hi is not None:
        amp[r > hi] = 0.0
    spec = amp * np.exp(2j * np.pi * rng.random((n, n)))
    img = np.real(np.fft.ifft2(spec))
    img -= img.min()
    return img / max(img.max(), 1e-9)


def blur(img, sigma, sigma_y=None):
    """Gaussian blur with wrap-around; sigma in pixels (separate y sigma for streaks)."""
    n = img.shape[0]
    fx, fy = freq(n)
    sy = sigma if sigma_y is None else sigma_y
    g = np.exp(-2 * (np.pi ** 2) * ((fx * sigma / n) ** 2 + (fy * sy / n) ** 2))
    return np.real(np.fft.ifft2(np.fft.fft2(img) * g))


def norm01(a):
    a = a - a.min()
    return a / max(a.max(), 1e-9)


def smoothstep(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)


def speckle(n, seed, density, sigma):
    """Random dots (pores, chips), blurred to a soft 0..1 mask."""
    rng = np.random.default_rng(seed)
    pts = (rng.random((n, n)) < density).astype(np.float64)
    return np.clip(norm01(blur(pts, sigma)) * 3.0, 0, 1)


def cracks(n, seed, count, length, width=1.2):
    """Wandering hairline cracks as a 0..1 mask (1 on a crack)."""
    rng = np.random.default_rng(seed)
    img = np.zeros((n, n))
    for _ in range(count):
        x, y = rng.random(2) * n
        ang = rng.random() * 2 * np.pi
        for _ in range(int(length * (0.5 + rng.random()))):
            ang += rng.normal(0, 0.06)
            x += np.cos(ang)
            y += np.sin(ang)
            img[int(y) % n, int(x) % n] = 1.0
            if rng.random() < 0.004:  # a branch
                ang += rng.choice([-1, 1]) * 0.9
    return np.clip(blur(img, width) * (width * 5.0), 0, 1)


def normal_from_height(h, strength):
    """Height (0..1) to a DirectX tangent-space normal map; strength is the height scale in pixels."""
    dx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * 0.5 * strength
    dy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * 0.5 * strength
    nx, ny, nz = -dx, -dy, np.ones_like(h)  # components along +U and +V (V runs down the image: DirectX)
    inv = 1.0 / np.sqrt(nx * nx + ny * ny + nz * nz)
    return np.stack([nx * inv * 0.5 + 0.5, ny * inv * 0.5 + 0.5, nz * inv * 0.5 + 0.5], -1)


def to_srgb(lin):
    lin = np.clip(lin, 0, 1)
    return np.where(lin <= 0.0031308, lin * 12.92, 1.055 * lin ** (1 / 2.4) - 0.055)


def colour(mask, rgb):
    return mask[..., None] * np.asarray(rgb, dtype=np.float64)[None, None, :]


def lerp(a, b, t):
    if a.ndim == 3 and np.ndim(t) == 2:
        t = t[..., None]
    return a * (1 - t) + b * t


def save(name, base_lin, tint_mask, height, normal_strength, ao, rough, metal):
    os.makedirs(OUT, exist_ok=True)
    bc = np.dstack([to_srgb(base_lin), np.clip(tint_mask, 0, 1)])
    Image.fromarray((bc * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, f"T_SG_{name}_BC.png"), optimize=True)
    nrm = normal_from_height(height, normal_strength)
    Image.fromarray((nrm * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(OUT, f"T_SG_{name}_N.png"), optimize=True)
    orm = np.stack([np.clip(ao, 0, 1), np.clip(rough, 0, 1), np.clip(metal, 0, 1)], -1)
    Image.fromarray((orm * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(OUT, f"T_SG_{name}_ORM.png"), optimize=True)
    print(f"wrote T_SG_{name}_BC/_N/_ORM ({base_lin.shape[0]} px)")


def grid_lines(n, every_x, every_y, width, offset_rows=False):
    """Soft groove mask for a regular grid of joints (1 in a joint). every_* in pixels (0 = none)."""
    y, x = np.mgrid[0:n, 0:n].astype(np.float64)
    m = np.zeros((n, n))
    if every_y:
        d = np.abs((y + every_y / 2) % every_y - every_y / 2)
        m = np.maximum(m, np.exp(-(d / width) ** 2))
    if every_x:
        xs = x + (np.floor(y / every_y) % 2) * every_x / 2 if (offset_rows and every_y) else x
        d = np.abs((xs + every_x / 2) % every_x - every_x / 2)
        m = np.maximum(m, np.exp(-(d / width) ** 2))
    return m


# ---------------------------------------------------------------------------- surfaces
def concrete_wall(n=2048):
    """Board-marked cast concrete, 4.8 m per tile: formwork panels 2.4 x 1.2 m, tie holes, rain streaks."""
    px_m = n / 4.8
    mottle = fractal(n, 11, beta=2.6, lo=1, hi=24)
    fine = fractal(n, 12, beta=1.2, lo=24)
    grain = fractal(n, 13, beta=0.4, lo=200)
    pores = speckle(n, 14, 0.0008, 0.7)
    # Bugholes: a few millimetres across, and they come in clusters where the pour trapped air.
    cluster = smoothstep(0.35, 0.75, fractal(n, 21, beta=2.4, lo=2, hi=20))
    pores *= 0.25 + 0.75 * cluster
    big_pores = speckle(n, 15, 0.00006, 0.75) * (0.15 + 0.85 * cluster)
    seams = grid_lines(n, 2.4 * px_m, 1.2 * px_m, 1.6, offset_rows=True)
    # Each formwork panel pours slightly lighter or darker.
    yy, xx = np.mgrid[0:n, 0:n]
    row = (yy // int(1.2 * px_m)) % 4
    col = ((xx + (row % 2) * int(1.2 * px_m)) // int(2.4 * px_m)) % 2
    rng = np.random.default_rng(16)
    panel = rng.normal(0, 1, (4, 2))[row, col]
    panel = blur(panel, 3.0)
    # Tie holes: four per panel.
    ties = np.zeros((n, n))
    for r in range(4):
        for c in range(2):
            for (u, v) in [(0.25, 0.3), (0.75, 0.3), (0.25, 0.75), (0.75, 0.75)]:
                cx = (c + u) * 2.4 * px_m + (r % 2) * 1.2 * px_m
                cy = (r + v) * 1.2 * px_m
                d2 = ((xx - cx + n / 2) % n - n / 2) ** 2 + ((yy - cy + n / 2) % n - n / 2) ** 2
                ties = np.maximum(ties, np.exp(-d2 / (0.009 * px_m) ** 2))
    # Rain streaks run down the wall from random starts; image y is world down on a side projection.
    streak_src = (np.random.default_rng(17).random((n, n)) < 0.00025).astype(np.float64)
    streaks = norm01(blur(streak_src, 2.0, 170.0)) ** 0.8
    streaks *= fractal(n, 18, beta=2.0, lo=2, hi=40)
    streaks = norm01(streaks)
    hair = cracks(n, 19, 2, 700, width=0.7)

    tone = 0.21 + 0.07 * (mottle - 0.5) + 0.04 * (fine - 0.5) + 0.025 * (grain - 0.5) + 0.014 * panel
    tone -= 0.04 * pores + 0.06 * big_pores + 0.05 * seams + 0.10 * ties + 0.04 * hair
    base = colour(np.clip(tone, 0.02, 1), (0.98, 0.985, 0.98))
    base = lerp(base, colour(np.ones((n, n)), (0.085, 0.075, 0.06)), 0.55 * streaks)           # dark run-off
    lime = smoothstep(0.62, 0.9, fractal(n, 20, beta=2.2, lo=2, hi=30)) * (1 - streaks)
    base = lerp(base, colour(np.ones((n, n)), (0.30, 0.30, 0.29)), 0.15 * lime)                # efflorescence

    height = 0.5 + 0.25 * (mottle - 0.5) + 0.10 * (fine - 0.5) + 0.05 * (grain - 0.5)
    height -= 0.08 * pores + 0.14 * big_pores + 0.35 * seams + 0.45 * ties + 0.12 * hair
    rough = 0.80 + 0.10 * (fine - 0.5) - 0.12 * streaks + 0.06 * lime
    ao = 1.0 - 0.2 * big_pores - 0.35 * seams - 0.6 * ties - 0.15 * hair - 0.06 * pores
    save("ConcreteWall", base, np.ones((n, n)), height, 14.0, ao, rough, np.zeros((n, n)))


def concrete_floor(n=2048):
    """Trowelled slab, 6 m per tile: saw-cut joints every 3 m, stains, tyre scuffs and hairline cracks."""
    px_m = n / 6.0
    mottle = fractal(n, 31, beta=2.8, lo=1, hi=20)
    swirl = fractal(n, 32, beta=1.8, lo=12, hi=120, aniso=(1.0, 0.35))
    grain = fractal(n, 33, beta=0.5, lo=180)
    pores = speckle(n, 34, 0.0005, 0.7)
    joints = grid_lines(n, 3.0 * px_m, 3.0 * px_m, 1.8)
    hair = cracks(n, 35, 3, 600, width=0.7)
    stains = smoothstep(0.55, 0.85, fractal(n, 36, beta=2.6, lo=2, hi=18))
    oil = smoothstep(0.80, 0.95, fractal(n, 37, beta=3.0, lo=3, hi=14))
    scuff = smoothstep(0.6, 0.9, fractal(n, 38, beta=1.6, lo=6, hi=90, aniso=(0.15, 1.0)))

    tone = 0.19 + 0.06 * (mottle - 0.5) + 0.03 * (swirl - 0.5) + 0.025 * (grain - 0.5)
    tone -= 0.04 * pores + 0.09 * joints + 0.05 * hair + 0.03 * stains + 0.02 * scuff
    base = colour(np.clip(tone, 0.02, 1), (0.98, 0.985, 0.98))
    base = lerp(base, colour(np.ones((n, n)), (0.06, 0.058, 0.055)), 0.35 * oil)
    height = 0.5 + 0.12 * (mottle - 0.5) + 0.07 * (swirl - 0.5) + 0.05 * (grain - 0.5)
    height -= 0.15 * pores + 0.55 * joints + 0.15 * hair
    # Polished by traffic and by stains; rough in the pores.
    rough = 0.68 + 0.14 * (swirl - 0.5) - 0.22 * stains - 0.4 * oil - 0.08 * scuff + 0.1 * pores
    ao = 1.0 - 0.5 * joints - 0.15 * hair - 0.1 * pores
    save("ConcreteFloor", base, np.ones((n, n)), height, 12.0, ao, rough, np.zeros((n, n)))


def rust_layer(n, seed):
    """Returns (rust mask 0..1, rust colour linear) with patchy orange-brown variation."""
    patches = fractal(n, seed, beta=2.3, lo=2, hi=60)
    detail = fractal(n, seed + 1, beta=1.2, lo=30)
    hue = fractal(n, seed + 2, beta=2.0, lo=4, hi=80)
    rust = lerp(colour(np.ones((n, n)), (0.16, 0.05, 0.02)), colour(np.ones((n, n)), (0.36, 0.14, 0.04)), hue)
    rust *= (0.7 + 0.6 * detail)[..., None]
    return patches, detail, rust


def painted_steel(n=1024):
    """Painted plate steel, 2 m per tile: chips and rust blooms, runs of rust below them, faint weld lines.
    The paint is stored near-white with alpha 1 so the material's Tint sets its colour; rust has alpha 0."""
    px_m = n / 2.0
    patches, detail, rust = rust_layer(n, 51)
    chips = smoothstep(0.72, 0.78, patches + 0.25 * (detail - 0.5))
    runs = norm01(blur(chips, 1.5, 60.0))
    runs = np.clip(runs * 1.6 - 0.1, 0, 1) * (1 - chips)
    orange_peel = fractal(n, 54, beta=1.0, lo=60)
    fade = fractal(n, 55, beta=2.6, lo=1, hi=12)
    welds = grid_lines(n, 0, 1.0 * px_m, 2.5)
    weld_bead = welds * (0.6 + 0.4 * fractal(n, 56, beta=0.8, lo=40))

    paint = colour(0.78 + 0.10 * (fade - 0.5) + 0.03 * (orange_peel - 0.5), (1, 1, 1))
    base = lerp(paint, rust, chips)
    base = lerp(base, rust * 0.8, 0.3 * runs)
    tint = (1 - chips) * (1 - 0.45 * runs)
    height = 0.5 + 0.03 * (orange_peel - 0.5) - 0.18 * chips + 0.1 * chips * detail + 0.25 * weld_bead
    rough = lerp(0.42 + 0.1 * (fade - 0.5), 0.88, np.clip(chips + 0.5 * runs, 0, 1))
    metal = np.zeros((n, n))  # paint and rust are both dielectric
    ao = 1.0 - 0.25 * chips - 0.15 * welds
    save("PaintedSteel", base, tint, height, 9.0, ao, rough, metal)


def tread_plate(n=1024):
    """Steel diamond tread plate, 0.8 m per tile: raised lozenges in a herringbone, worn bright on top."""
    cells = 16
    y, x = np.mgrid[0:n, 0:n].astype(np.float64)
    u = x / n * cells
    v = y / n * cells
    height = np.zeros((n, n))
    for (ou, ov, ang) in [(0.0, 0.0, 0.6), (0.5, 0.5, -0.6)]:
        du = (u + ou) % 1.0 - 0.5
        dv = (v + ov) % 1.0 - 0.5
        a = du * np.cos(ang) + dv * np.sin(ang)
        b = -du * np.sin(ang) + dv * np.cos(ang)
        height = np.maximum(height, smoothstep(1.0, 0.55, (a / 0.36) ** 2 + (b / 0.085) ** 2))
    wear = fractal(n, 61, beta=2.4, lo=1, hi=16)
    dirt = fractal(n, 62, beta=1.8, lo=4, hi=80)
    grain = fractal(n, 63, beta=0.6, lo=120)
    patches, detail, rust = rust_layer(n, 64)
    rusted = 0.6 * smoothstep(0.70, 0.90, patches) * (1 - 0.8 * height)  # a little rust between the lozenges
    steel = colour(0.36 + 0.10 * height * wear + 0.04 * (grain - 0.5) - 0.10 * dirt * (1 - height), (0.95, 0.97, 1.0))
    base = lerp(steel, rust, rusted)
    rough = 0.45 - 0.20 * height * wear + 0.25 * dirt * (1 - height)
    rough = lerp(rough, 0.9, rusted)
    metal = 1.0 - rusted
    h = 0.35 + 0.6 * height + 0.03 * (grain - 0.5)
    ao = 1.0 - 0.35 * (blur(height, 6.0) - height * 0.8).clip(0, 1)
    save("TreadPlate", base, np.zeros((n, n)), h, 14.0, ao, rough, metal)


def corrugated(n=1024):
    """Corrugated sheet, 2 m per tile: ribs run along image y (down a wall), screws on lap lines, rust at laps.
    Near-white with alpha so Tint colours it: galvanised grey for roofs, paint colours for containers."""
    px_m = n / 2.0
    y, x = np.mgrid[0:n, 0:n].astype(np.float64)
    ribs = 26   # 77 mm pitch
    wave = 0.5 + 0.5 * np.cos(x / n * ribs * 2 * np.pi)
    wave = wave ** 0.8
    laps = grid_lines(n, 0, 1.0 * px_m, 2.0)
    screws = np.zeros((n, n))
    for ly in (0.5 * px_m, 1.5 * px_m):
        for k in range(0, ribs, 4):
            cx = k * n / ribs
            d2 = ((x - cx + n / 2) % n - n / 2) ** 2 + (y - ly - 8) ** 2
            screws = np.maximum(screws, np.exp(-d2 / 4.0 ** 2))
    patches, detail, rust = rust_layer(n, 71)
    lap_band = np.exp(-(np.abs((y + 0.5 * px_m) % (1.0 * px_m) - 0.5 * px_m) / (0.12 * px_m)) ** 2)
    rusted = smoothstep(0.62, 0.85, patches + 0.25 * lap_band + 0.3 * blur(screws, 6.0, 40.0) - 0.1)
    fade = fractal(n, 74, beta=2.5, lo=1, hi=10)
    spangle = fractal(n, 75, beta=0.9, lo=50)
    sheet = colour(0.74 + 0.12 * (fade - 0.5) + 0.05 * (spangle - 0.5), (1, 1, 1))
    base = lerp(sheet, rust, rusted)
    base = lerp(base, colour(np.ones((n, n)), (0.10, 0.10, 0.10)), 0.6 * screws)
    tint = (1 - rusted) * (1 - screws)
    height = 0.5 * wave - 0.15 * laps + 0.25 * screws - 0.04 * rusted * detail
    rough = lerp(0.58 + 0.10 * (fade - 0.5), 0.9, rusted)   # weathered zinc, not fresh galvanising
    metal = np.zeros((n, n))
    ao = 0.86 + 0.14 * wave - 0.2 * laps
    save("Corrugated", base, tint, height, 13.0, ao, rough, metal)


def water_normal(n=1024):
    """Wind ripples for the water surface, 8 m per tile. Normal only (the material pans two copies)."""
    big = fractal(n, 81, beta=3.0, lo=2, hi=14, aniso=(1.0, 0.55))
    small = fractal(n, 82, beta=2.2, lo=10, hi=90, aniso=(1.0, 0.7))
    nrm = normal_from_height(0.65 * big + 0.35 * small, 40.0)
    os.makedirs(OUT, exist_ok=True)
    Image.fromarray((nrm * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(OUT, "T_SG_Water_N.png"), optimize=True)
    print(f"wrote T_SG_Water_N ({n} px)")


def cells(n, seed, count, warp=0.0, warp_seed=0):
    """Distance to the nearest wall of a tiling net of cells (count across the tile), in cell widths:
    0 on a wall, about 0.5 in the middle of a cell. warp bends the net (in cell widths)."""
    rng = np.random.default_rng(seed)
    px, py = rng.random((count, count)), rng.random((count, count))
    y, x = np.mgrid[0:n, 0:n].astype(np.float64) * (count / float(n))
    if warp > 0:
        x = x + warp * 4.0 * (fractal(n, warp_seed, beta=2.2, lo=2, hi=count) - 0.5)
        y = y + warp * 4.0 * (fractal(n, warp_seed + 1, beta=2.2, lo=2, hi=count) - 0.5)
    ix, iy = np.floor(x).astype(int), np.floor(y).astype(int)
    f1 = np.full((n, n), 9.0)
    f2 = np.full((n, n), 9.0)
    for dy in (-1, 0, 1):
        for dx in (-1, 0, 1):
            cx, cy = ix + dx, iy + dy
            d = np.hypot(cx + px[cy % count, cx % count] - x, cy + py[cy % count, cx % count] - y)
            f2 = np.minimum(f2, np.maximum(f1, d))
            f1 = np.minimum(f1, d)
    return 0.5 * (f2 - f1)


def foam(n=1024):
    """Sea foam for M_SG_Water, three masks in one texture (linear, no alpha):
    R froth: a fine net of bubble walls (cells about 1/36 of the tile), 1 on a wall, falling to 0 in
      the middle of each bubble;
    G lace: the same at a coarser size (cells about 1/9 of the tile, bent out of shape), with the walls
      thick in some places and thread-thin in others. Both are slopes, not black and white: the
      material adds an amount to them and keeps what passes 1, so more foam means thicker walls and
      less means the holes grow until only threads are left;
    B patches: a few broad shapes a tile, spread evenly over 0..1, for where crests break and (read
      stretched along the wind) for the streaks."""
    fine = cells(n, 111, 36, warp=0.35, warp_seed=112)
    froth = np.clip(1.0 - fine / 0.30, 0, 1)
    coarse = cells(n, 114, 9, warp=0.30, warp_seed=115)
    thick = 0.16 + 0.26 * fractal(n, 117, beta=2.4, lo=2, hi=20)
    lace = np.clip(1.0 - coarse / thick, 0, 1)
    patches = fractal(n, 106, beta=2.8, lo=1, hi=7)
    # Spread to the full range with half the texture either side of 0.5, so a threshold means a share of the sea.
    order = np.argsort(np.argsort(patches.ravel())).reshape(n, n) / float(n * n - 1)
    os.makedirs(OUT, exist_ok=True)
    Image.fromarray((np.stack([froth, lace, order], -1) * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(OUT, "T_SG_Foam.png"), optimize=True)
    print(f"wrote T_SG_Foam ({n} px); froth mean {froth.mean():.2f}, lace mean {lace.mean():.2f}")


def tidewall_shore():
    """T_SG_TidewallShore: how far each point of Tidewall's sea is from the nearest thing standing in
    it (the sea wall under the map, the offshore tower), for M_SG_Water's shoreline foam. One channel,
    0 at the wall to 1 at "rangeM" metres or more, a pixel every "cellM" metres over the rectangle
    that Tools/tidewall/blockout.py writes as "shoreMap" in Content/Data/Blockout/Tidewall.json. Not
    square, not tiling, no mips. The pieces are found as blockout.py's shore_rects finds them, and
    the "id" it gave them is written to T_SG_TidewallShore.id, which ci/check_repo.py compares with
    the JSON: rerun this (and make_materials.py) whenever the sea wall changes."""
    import hashlib
    import json
    data = json.load(open(os.path.join(ROOT, "Content", "Data", "Blockout", "Tidewall.json")))
    sm = data["shoreMap"]
    rects = sorted([round(b["x"], 4), round(b["y"], 4), round(b["x"] + b["w"], 4), round(b["y"] + b["h"], 4)]
                   for b in data["boxes"] if b["kind"] != "water" and b.get("name") != "Sea" and "rot" not in b and b["z0"] < sm["seaZ"] < b["z1"])
    ident = hashlib.sha256(json.dumps(rects).encode()).hexdigest()[:16]
    if ident != sm["id"]:
        raise SystemExit("T_SG_TidewallShore: the pieces found here do not match blockout.py's shoreMap id; the two rules have drifted apart")
    cell, reach = sm["cellM"], sm["rangeM"]
    w, h = int(round(sm["w"] / cell)), int(round(sm["h"] / cell))
    xs = sm["x"] + (np.arange(w) + 0.5) * cell
    ys = sm["y"] + (np.arange(h) + 0.5) * cell
    dist = np.full((h, w), reach, dtype=np.float64)
    for (x0, y0, x1, y1) in rects:
        dx = np.maximum(np.maximum(x0 - xs, xs - x1), 0.0)[None, :]
        dy = np.maximum(np.maximum(y0 - ys, ys - y1), 0.0)[:, None]
        if dx.min() >= reach and dy.min() >= reach:
            continue
        dist = np.minimum(dist, np.sqrt(dx * dx + dy * dy))
    img = (np.clip(dist / reach, 0, 1) * 255 + 0.5).astype(np.uint8)
    os.makedirs(OUT, exist_ok=True)
    Image.fromarray(np.stack([img, img, img], -1), "RGB").save(os.path.join(OUT, "T_SG_TidewallShore.png"), optimize=True)
    with open(os.path.join(OUT, "T_SG_TidewallShore.id"), "w", newline="\n") as f:
        f.write(ident + "\n")
    print(f"wrote T_SG_TidewallShore ({w} x {h} px, {len(rects)} pieces, id {ident})")


def macro(n=1024):
    """Large-scale variation, sampled once per 30 m so tiles don't repeat by eye.
    R broad light/dark, G damp patches, B dirt that gathers low on walls (used with world height).
    A is the slab's low spots, where puddles stand: the material samples it every few metres and puts
    the water line at 0.5. It is scaled so that 20% of the texture is above 0.5, with a wide margin
    either side so the material can raise or lower the water."""
    r = fractal(n, 91, beta=2.6, lo=1, hi=30)
    g = smoothstep(0.5, 0.8, fractal(n, 92, beta=2.9, lo=1, hi=16))
    b = fractal(n, 93, beta=2.0, lo=2, hi=60)
    low = fractal(n, 94, beta=3.4, lo=3, hi=40) + 0.10 * fractal(n, 95, beta=2.0, lo=30, hi=160)
    line = np.quantile(low, 0.80)
    a = np.clip(0.5 + (low - line) / (4.0 * low.std()), 0, 1)
    os.makedirs(OUT, exist_ok=True)
    Image.fromarray((np.stack([r, g, b, a], -1) * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUT, "T_SG_Macro.png"), optimize=True)
    print(f"wrote T_SG_Macro ({n} px); puddle cover at the 0.5 line: {(a > 0.5).mean():.2f}, at +0.12: {(a > 0.38).mean():.2f}")


SURFACES = {
    "ConcreteWall": concrete_wall, "ConcreteFloor": concrete_floor, "PaintedSteel": painted_steel,
    "TreadPlate": tread_plate, "Corrugated": corrugated, "Water": water_normal, "Foam": foam, "Macro": macro, "TidewallShore": tidewall_shore,
}

if __name__ == "__main__":
    wanted = sys.argv[1:]
    for name, fn in SURFACES.items():
        if not wanted or any(w.lower() in name.lower() for w in wanted):
            fn()
