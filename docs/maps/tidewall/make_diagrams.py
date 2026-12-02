#!/usr/bin/env python3
"""Generates the Tidewall layout diagrams (SVG) from one table of blockout shapes.

All numbers are metres in map space: x runs west->east (0..140), y runs
north->south (0..80), north is the ocean. The map is mirrored across x = 70,
so west-half shapes are listed once and mirrored. Edit the tables, then run:
    python3 make_diagrams.py   (writes the SVGs next to this file)
"""
import os, math

S = 8          # pixels per metre
MX, MY = 40, 96  # margins
W, H = 140, 80
OUT = os.path.dirname(os.path.abspath(__file__))

LEVEL = {  # name: (elevation label, fill)
    "U": ("+7 m", "#9cc0e6"),   # gantry catwalks, crane deck
    "G": ("+3.5 m", "#c3aee6"), # annex mezzanine, turbine gallery
    "F": ("0 m", "#dcdcdc"),    # spawns, annex, pump hall, basin rim
    "D": ("-2 m", "#b9d3a8"),   # container dock
    "S": ("-1.5 m", "#ecd49e"), # sluice rooms
    "T": ("-4 m", "#86b9b5"),   # spillway tunnels, outfall basin
}

def mirror(x, w):
    return W - x - w

# (x, y, w, h, level, label)
AREAS_WEST = [
    (16, 0, 54, 20, "D", ""),                         # dock (west half; joined at centre)
    (61, 17, 2, 7, "G", ""),                          # North Stairs +3.5 landing
    (0, 22, 16, 36, "F", "SPAWN\nGatehouse"),
    (20, 20, 20, 32, "F", "Annex"),
    (28, 52, 14, 10, "S", "Sluice\nRoom"),
    (42, 53, 10, 3, "S", ""),                         # Rim Passage (ramp 0 -> -1.5)
    (14, 62, 18, 10, "T", "Spillway"),                # tunnel seg 1 (8 m channel + 2 m ledge)
    (32, 65, 20, 10, "T", "Spillway"),                # tunnel seg 2
    (22, 22, 18, 12, "G", "Mezz"),                    # annex mezzanine +3.5
    (10, 9, 52, 3, "U", ""),                          # catwalk
    (34, 3, 8, 6, "U", "Winch\nHouse"),
    (34, 12, 10, 6, "U", "Apron"),                    # Winch Apron
    (16, 26, 3, 2, "F", ""),                          # dock-steps door landing (door y 26-28)
    (16, 36, 4, 6, "F", ""),                          # spawn -> Annex door passage
]
# extra -2.5 m walkways (drawn with the ledges): culvert landing, sluice landing, ledge jog
LANDINGS_WEST = [(10, 62, 4, 10), (36, 65, 4, 2), (31, 70, 3, 5)]
# North Stairs: +3.5 landing (61-63) with a door into the gallery; 0 m foyer at the North Door
NSTAIR_WEST = [(61, 17, 2, 7, "G")]
FOYER = (68, 20, 4, 4)
AREAS_CENTRE = [
    (52, 0, 36, 20, "D", "Container Dock"),
    (68, 20, 4, 4, "F", ""),                          # North Door foyer (foot of both North Stairs; walled from the dock)
    (68.5, 17, 3, 3, "U", ""),                        # North Stairs +7 top landing
    (40, 24, 60, 28, "F", "PUMP HALL"),
    (52, 52, 36, 4, "F", "Basin Rim"),
    (52, 56, 36, 24, "T", "OUTFALL BASIN (open sky)"),
    (40, 24, 60, 3.4, "G", ""),                       # turbine gallery (sealed in Calm)
    (66, 24, 8, 6, "G", ""),                          # gallery Booth
    (62, 2, 16, 15, "U", ""),                         # crane deck
]
GALLERY = [(40, 24, 60, 3.4), (66, 24, 8, 6)]
# tunnel ledges (dry walkway at -2.5 m)
LEDGES_WEST = [(14, 70, 18, 2), (32, 73, 20, 2), (10, 62, 4, 10), (36, 65, 4, 2), (31, 70, 3, 5)]
# full-height solids: (x, y, w, h, level) -- level is where it blocks sight
SOLIDS_WEST = [
    (24, 14, 6, 2.5, "D"), (30, 3, 2.5, 6, "D"), (46, 13, 6, 2.5, "D"), (52, 4, 6, 2.5, "D"),  # containers
    (24, 6, 2.5, 6, "D"), (16, 3, 6, 2.5, "D"),                                               # containers
    (58, 0, 2, 9, "UD"), (58, 15, 2, 5, "UD"),        # rail buffer towers (dock to +10)
    (58, 9, 2, 3, "D"), (58, 12, 2, 3, "U"),          # catwalk pier (dock level) / screen (+7); dock gap y 12-15
    (44, 30, 2, 2, "F"), (44, 46, 2, 2, "F"),         # crates
    (54, 24, 3, 7, "F"), (65, 29, 1.5, 7.5, "F"),         # north aisle pipe banks P1, P2
    (54, 45, 3, 7, "F"), (65, 39.5, 1.5, 7.5, "F"),         # south aisle pipe banks
    (46, 24, 2, 1.8, "G"), (50, 25.6, 2, 1.8, "G"),   # gallery ducts (staggered, overlapping, 1.6 m lanes)
    (36, 13, 2, 2, "U"),                              # apron crate stack
    (60, 52, 2, 2, "R"), (66, 54, 4, 2, "R"),         # Rim pump housings (break the Rim line)
    (39.5, 20, 1, 15, "F"), (39.5, 41, 1, 11, "F"),  # Annex / hall wall (Main Door gap y 35-41)
    (29, 30, 2, 16, "F"),                             # Annex loading counter (breaks lines through the Main Door)
    (9, 24, 1.5, 15, "F"), (9, 41, 1.5, 15, "F"),     # spawn hall baffle wall, 2 m gap facing the Annex door
    (6, 35, 1.5, 10, "F"),                            # return screen behind the gap (spawn points x < 6)
    (18, 69, 1, 1, "T"), (24, 69, 1, 1, "T"), (30, 69, 1, 1, "T"),   # culvert pillars, seg 1
    (38, 72, 1, 1, "T"), (44, 72, 1, 1, "T"), (50, 72, 1, 1, "T"),   # culvert pillars, seg 2
    (43, 67, 1.5, 6, "T"), (14, 62, 1, 8, "T"),                            # old sluice-gate post, mid-channel
]
SOLIDS_CENTRE = [
    (64, 7, 12, 6, "U"),                              # crane machinery house
    (62, 2, 1.5, 1.5, "UD"), (76.5, 2, 1.5, 1.5, "UD"), (62, 15.5, 1.5, 1.5, "UD"), (76.5, 15.5, 1.5, 1.5, "UD"),
    (64, 9, 12, 7, "D"),                              # crane pit (dock level, under the deck)
    (68, 60, 4, 20, "T"),                             # Outfall Valve Tower (bridge passes through a gate)
    (68, 72.3, 1, 1.8, "B"), (71, 73.9, 1, 1.8, "B"), # staggered hoist housings in the gate (1.6 m lanes)
]
WINCH_HOUSES_WEST = [(34, 3, 8, 6)]                   # walls block sight (door + window)
LOWCOVER_WEST = [(58, 63, 3, 2), (60, 70, 3, 2), (39, 16, 3, 1)]   # basin baffles 1.2 m; apron low cover
LOWCOVER_CENTRE = [(68, 44.5, 4, 1.5)]
DRUMS_WEST = [(50, 38), (60, 38)]                     # turbine drums r = 3
STAIRS_WEST = [  # (x, y, w, h, label)  3 m flights
    (12, 12, 3, 12.5, "0>+7"), (16, 20, 3, 6, "0>-2"), (28, 12, 3, 10, "+3.5>+7"),
    (23, 34, 3, 6, "0>+3.5"), (32, 48, 4, 4, "0>-1.5"), (36, 62, 4, 3, "-1.5>-2.5"),
    (10, 58, 4, 4, "0>-2.5"), (42, 0.5, 6, 8.5, "-2>+7"), (54, 56, 3, 8, "0>-4"),
    (63, 17, 5.5, 3, "+7>+3.5"), (63, 20.5, 5.5, 3, "+3.5>0"), (66.5, 30, 3.5, 5.5, "0>+3.5"),
    (20.5, 16.5, 4, 3.5, "-2>0"),                     # Annex dock door steps (dock -> Annex ground floor)
]
# doors: (x, y, w, h, kind)  kind: main (closes in Surge), door, shutter (opens in Surge)
DOORS_WEST = [(39.5, 35, 1, 6, "main"), (39.5, 24, 1, 3, "shutter"), (61, 23.5, 2, 1, "shutter"),
              (20.5, 19.5, 4, 1, "door")]               # Annex dock door: dock steps -> Annex ground floor
DOORS_CENTRE = [(68, 23.5, 4, 1, "door"), (68, 51.5, 4, 1, "door")]
# crew stations (TIDEWALL.md section 11): hand chains on both jambs and both faces of the South Door
STATION_CHAINS = [(67.6, 51.0), (72.4, 51.0), (67.6, 53.0), (72.4, 53.0)]

RELAYS = {
    "calm": [("A", 39, 15), ("B", 70, 38), ("C", 101, 15)],
    "surge": [("A", 51.5, 74), ("B", 70, 27), ("C", 88.5, 74)],
}
SITES = [("WINCH", 96, 3, 14, 15), ("SLUICE", 98, 52, 14, 10)]   # Groundstrike sites (defenders east)

SIGHT = {
    "calm": [((13, 10.5), (64, 10.5), "51 m"), ((79, 11), (97, 14), "18 m"),
             ((41, 36), (64, 29), "24 m"), ((63, 53), (58, 74), "22 m"),
             ((15.5, 66), (32, 67), "17 m")],
    "surge": [((13, 10.5), (64, 10.5), "51 m"), ((52.5, 24.8), (66, 24.8), "14 m"),
              ((70, 29), (58, 48), "22 m"), ((32, 74), (68, 74), "36 m"),
              ((14, 71), (32, 71), "18 m")],
}

# ---------------------------------------------------------------------------
# Sightline cap check. For each sight zone: the rectangles a line may pass
# through (lines leaving them hit a wall) and the solids that block it.
CAP = 55.0

def mir_rect(r):
    return (mirror(r[0], r[2]), r[1], r[2], r[3])

def both(rects):
    out = []
    for r in rects:
        out.append(tuple(r[:4])); out.append(mir_rect(r))
    return out

def zone_solids(tag):
    sol = [s[:4] for s in SOLIDS_WEST if tag in s[4]]
    sol = both(sol) + [s[:4] for s in SOLIDS_CENTRE if tag in s[4]]
    return sol

def zones():
    z = {}
    up_walk = both([(10, 9, 52, 3), (34, 12, 10, 6), (12, 12, 3, 2), (28, 12, 3, 2)]) + [(62, 2, 16, 15)]
    z["upper +7 (catwalks, crane deck, aprons)"] = dict(
        walk=up_walk, region=[(10, 0, 120, 20)],
        solids=zone_solids("U") + both(WINCH_HOUSES_WEST), circles=[])
    z["dock -2"] = dict(walk=[(16, 0, 108, 20)], region=[(16, 0, 108, 20)],
                        solids=zone_solids("D") + both([(42, 0.5, 6, 8.5)]), circles=[])
    hall = [(40, 24, 60, 28)] + both([(20, 20, 20, 32), (39.5, 35, 1, 6), (16, 36, 4, 6), (0, 22, 16, 36),
                                      (16, 26, 3, 2), (12, 12, 3, 12.5), (10, 58, 4, 4),
                                      (20.5, 16.5, 4, 3.5)])   # Annex dock door steps
    z["ground 0 (spawn, Annex, hall; Calm doors open)"] = dict(
        walk=hall, region=hall, solids=zone_solids("F"),
        circles=[(x, y, 3) for (x, y) in DRUMS_WEST] + [(W - x, y, 3) for (x, y) in DRUMS_WEST],
        spawn=both([(0, 22, 6, 36)]),
        damage=both([(0, 22, 16, 36), (16, 36, 4, 6), (16, 26, 3, 2), (10, 12, 6, 12.5), (10, 58, 4, 4)]))
    rim = [(52, 52, 36, 4)] + both([(42, 53, 10, 3), (28, 52, 14, 10)])
    z["rim 0 / passages / sluice rooms"] = dict(walk=rim, region=rim, solids=zone_solids("R"), circles=[])
    gal = GALLERY + both([(22, 22, 18, 12)])
    z["gallery +3.5 (Surge, Mezz to Mezz)"] = dict(walk=gal, region=gal, solids=zone_solids("G"), circles=[])
    low = both([(14, 62, 18, 10), (32, 65, 20, 10), (10, 62, 4, 10)]) + [(52, 56, 36, 24)]
    z["spillway + basin -4"] = dict(walk=low, region=low, solids=zone_solids("T"), circles=[])
    br = both([(32, 73, 20, 2), (31, 70, 3, 5), (14, 70, 18, 2)]) + [(52, 72.3, 36, 3.4)]
    z["ledge + bridge (Surge)"] = dict(walk=br, region=br, solids=zone_solids("B"), circles=[])
    return z

def inside(px_, py_, rects):
    return any(x <= px_ <= x + w and y <= py_ <= y + h for (x, y, w, h) in rects)

def seg_hits_rect(a, b, r):
    x0, y0 = a; dx, dy = b[0] - a[0], b[1] - a[1]
    t0, t1 = 0.0, 1.0
    for p, q in ((-dx, x0 - r[0]), (dx, r[0] + r[2] - x0), (-dy, y0 - r[1]), (dy, r[1] + r[3] - y0)):
        if p == 0:
            if q <= 0: return False
        else:
            t = q / p
            if p < 0: t0 = max(t0, t)
            else: t1 = min(t1, t)
            if t0 >= t1: return False
    return True

def seg_hits_circle(a, b, c):
    (cx, cy, r) = c
    dx, dy = b[0] - a[0], b[1] - a[1]
    L2 = dx * dx + dy * dy or 1e-9
    t = max(0, min(1, ((cx - a[0]) * dx + (cy - a[1]) * dy) / L2))
    px_, py_ = a[0] + t * dx, a[1] + t * dy
    return (px_ - cx) ** 2 + (py_ - cy) ** 2 < r * r

def clear(a, b, z):
    L = math.dist(a, b)
    n = max(2, int(L / 0.5))
    for i in range(n + 1):
        t = i / n
        if not inside(a[0] + t * (b[0] - a[0]), a[1] + t * (b[1] - a[1]), z["region"]):
            return False
    if any(seg_hits_rect(a, b, r) for r in z["solids"]): return False
    if any(seg_hits_circle(a, b, c) for c in z["circles"]): return False
    return True

def walk_points(z, step=1.0, inset=0.5):
    pts = []
    for (x0, y0, w0, h0) in z["walk"]:
        x, y, w, h = x0 + inset, y0 + inset, w0 - 2 * inset, h0 - 2 * inset
        i = 0
        while i <= w:
            j = 0
            while j <= h:
                p = (x + i, y + j)
                if not any(seg_hits_rect(p, p, r) or (r[0] < p[0] < r[0]+r[2] and r[1] < p[1] < r[1]+r[3]) for r in z["solids"]):
                    pts.append(p)
                j += step
            i += step
    return pts

def spawn_exposure(step=1.0):
    """Clear lines from anywhere outside a spawn hall to its inner spawn area."""
    import numpy as np
    out = []
    for name, z in zones().items():
        if "spawn" not in z: continue
        pts = walk_points(z, step, 0.42)
        inner = np.array([p for p in pts if inside(p[0], p[1], z["spawn"])])
        outer = np.array([p for p in pts if not inside(p[0], p[1], z["damage"])])
        for k in range(0, len(outer), 50):
            o_ = outer[k:k + 50]
            A = np.repeat(o_, len(inner), 0); B = np.tile(inner, (len(o_), 1))
            ok = _clear_batch(A, B, z, np)
            for a, b in zip(A[ok], B[ok]):
                out.append((round(float(np.linalg.norm(a - b)), 1), tuple(a), tuple(b)))
    return out

def _clear_batch(A, B, z, np):
    """Vectorised version of clear() for arrays of segment endpoints A, B (K x 2)."""
    K = len(A)
    ok = np.ones(K, bool)
    L = np.linalg.norm(B - A, axis=1)
    n = int(np.ceil(L.max() / 0.5)) + 1
    t = np.linspace(0, 1, n)[None, :, None]
    P = A[:, None, :] + t * (B - A)[:, None, :]            # K x n x 2
    inside_any = np.zeros(P.shape[:2], bool)
    for (x, y, w, h) in z["region"]:
        inside_any |= (P[..., 0] >= x) & (P[..., 0] <= x + w) & (P[..., 1] >= y) & (P[..., 1] <= y + h)
    ok &= inside_any.all(1)
    d = B - A
    for (x, y, w, h) in z["solids"]:
        t0 = np.zeros(K); t1 = np.ones(K); hit = np.ones(K, bool)
        for p_, q_ in ((-d[:, 0], A[:, 0] - x), (d[:, 0], x + w - A[:, 0]), (-d[:, 1], A[:, 1] - y), (d[:, 1], y + h - A[:, 1])):
            zero = p_ == 0
            hit &= ~(zero & (q_ <= 0))
            with np.errstate(divide="ignore", invalid="ignore"):
                tt = np.where(zero, 0, q_ / np.where(zero, 1, p_))
            t0 = np.where(~zero & (p_ < 0), np.maximum(t0, tt), t0)
            t1 = np.where(~zero & (p_ > 0), np.minimum(t1, tt), t1)
        hit &= t0 < t1
        ok &= ~hit
    for (cx, cy, r) in z["circles"]:
        L2 = (d ** 2).sum(1) + 1e-9
        tt = np.clip(((cx - A[:, 0]) * d[:, 0] + (cy - A[:, 1]) * d[:, 1]) / L2, 0, 1)
        px_ = A[:, 0] + tt * d[:, 0]; py_ = A[:, 1] + tt * d[:, 1]
        ok &= (px_ - cx) ** 2 + (py_ - cy) ** 2 >= r * r
    return ok

def check_sightlines(step=0.5, floor=35.0, verbose=True):
    """Longest clear line per zone: candidate pairs longer than `floor`, tested longest-first in batches."""
    import numpy as np
    worst = {}
    for name, z in zones().items():
        pts = np.array(walk_points(z, step, 0.42), dtype=np.float64)
        I, J, D = [], [], []
        for s0 in range(0, len(pts), 1000):
            blk = pts[s0:s0 + 1000]
            dd = np.sqrt(((blk[:, None, :] - pts[None, :, :]) ** 2).sum(-1))
            ii, jj = np.nonzero(dd > floor)
            m = jj > ii + s0
            I.append(ii[m] + s0); J.append(jj[m]); D.append(dd[ii[m], jj[m]])
        best = (0.0, None, None)
        I, J, D = np.concatenate(I), np.concatenate(J), np.concatenate(D)
        order = np.argsort(-D)
        for b0 in range(0, len(order), 4000):
            idx = order[b0:b0 + 4000]
            ok = _clear_batch(pts[I[idx]], pts[J[idx]], z, np)
            if ok.any():
                k = idx[np.argmax(ok)]
                best = (float(D[k]), tuple(pts[I[k]]), tuple(pts[J[k]]))
                break
        worst[name] = best
        if verbose:
            print(f"  .. {name}: {best[0]:.1f} m", flush=True)
    return worst

def px(x): return MX + x * S
def py(y): return MY + y * S

def esc(t): return t.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")

def text(x, y, t, size=11, weight="normal", fill="#222", anchor="middle"):
    lines = t.split("\n")
    out = []
    for i, ln in enumerate(lines):
        dy = (i - (len(lines) - 1) / 2) * (size + 2)
        out.append(f'<text x="{x:.1f}" y="{y + dy + size/3:.1f}" font-size="{size}" font-weight="{weight}" '
                   f'fill="{fill}" text-anchor="{anchor}" font-family="Helvetica,Arial,sans-serif">{esc(ln)}</text>')
    return "\n".join(out)

def both_halves(items, xi=0, wi=2):
    res = []
    for it in items:
        res.append(it)
        it2 = list(it); it2[xi] = mirror(it[xi], it[wi])
        for j, v in enumerate(it2):
            if isinstance(v, str) and "Gatehouse" in v: it2[j] = v.replace("Gatehouse", "Intake")
        res.append(tuple(it2))
    return res

def rect(x, y, w, h, fill, extra=""):
    return f'<rect x="{px(x):.1f}" y="{py(y):.1f}" width="{w*S:.1f}" height="{h*S:.1f}" fill="{fill}" {extra}/>'

def build(state):
    surge = state == "surge"
    o = []
    vw, vh = MX * 2 + W * S, MY + H * S + 166
    o.append(f'<svg xmlns="http://www.w3.org/2000/svg" width="{vw}" height="{vh}" viewBox="0 0 {vw} {vh}">')
    o.append('<defs><pattern id="stairs" width="6" height="6" patternUnits="userSpaceOnUse">'
             '<path d="M0 3 H6" stroke="#555" stroke-width="1.2"/></pattern>'
             '<pattern id="water" width="10" height="10" patternUnits="userSpaceOnUse" patternTransform="rotate(30)">'
             '<path d="M0 5 H10" stroke="#1d5fa8" stroke-width="1.4" opacity="0.55"/></pattern>'
             '<pattern id="low" width="5" height="5" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
             '<path d="M0 2.5 H5" stroke="#333" stroke-width="1.5"/></pattern></defs>')
    o.append(f'<rect width="{vw}" height="{vh}" fill="#ffffff"/>')
    title = "TIDEWALL — top-down, " + ("SURGE (after Turbine Surge)" if surge else "CALM (before the Shift)")
    o.append(text(MX, 24, title, 18, "bold", anchor="start"))
    o.append(text(MX, 46, "Metres (ticks every 10 m). North = ocean. Mirrored across x = 70. Teams: West (Gatehouse) / East (Intake). Stair labels give elevations from>to.", 12, anchor="start", fill="#444"))
    o.append(f'<rect x="{px(0)}" y="{py(-3)}" width="{W*S}" height="{3*S}" fill="#5b86b0"/>')
    o.append(text(px(70), py(-1.5), "OCEAN — offshore Stormglass tower to the north (orientation landmark)", 11, fill="#fff"))
    o.append(f'<rect x="{px(0)}" y="{py(80)}" width="{W*S}" height="{3*S}" fill="#8a7f72"/>')
    o.append(text(px(70), py(81.5), "CITY SIDE — sea wall boundary (out of bounds)", 11, fill="#fff"))
    o.append(rect(0, 0, W, H, "#f4f1ea", 'stroke="#999"'))
    # ticks
    for t in range(0, W + 1, 10):
        o.append(f'<line x1="{px(t)}" y1="{py(-3)-6}" x2="{px(t)}" y2="{py(-3)}" stroke="#666"/>')
        o.append(text(px(t), py(-3) - 12, str(t), 9, fill="#666"))
    for t in range(0, H + 1, 10):
        o.append(f'<line x1="{px(0)-6}" y1="{py(t)}" x2="{px(0)}" y2="{py(t)}" stroke="#666"/>')
        o.append(text(px(0) - 10, py(t), str(t), 9, fill="#666", anchor="end"))

    areas = both_halves(AREAS_WEST) + AREAS_CENTRE
    for lvl in ["D", "T", "S", "F", "G", "U"]:
        for (x, y, w, h, l, lab) in areas:
            if l != lvl: continue
            extra = 'stroke="#555" stroke-width="1"'
            if l == "G" and (x, y, w, h) in GALLERY and not surge:
                extra += ' fill-opacity="0.35" stroke-dasharray="4 3"'
            o.append(rect(x, y, w, h, LEVEL[l][1], extra))
        for (x, y, w, h, tag) in both_halves(SOLIDS_WEST) + SOLIDS_CENTRE:
            draw_at = "U" if "U" in tag else ("F" if tag == "R" else tag)
            if draw_at != lvl: continue
            dock_box = tag == "D" and not (x == 64 and y == 9) and not (x == 58)
            o.append(rect(x, y, w, h, "#6b5440" if dock_box else "#2b2b2b",
                          'opacity="0.55"' if tag == "D" and not dock_box else ""))
        if lvl == "T":
            if surge:
                for (x, y, w, h, l, lab) in areas:
                    if l == "T": o.append(rect(x, y, w, h, "url(#water)"))
            for (lx, ly, lw, lh) in both_halves(LEDGES_WEST):
                o.append(rect(lx, ly, lw, lh, "#d5ecea", 'stroke="#557" stroke-width="0.6"'))
            for (x, y, w, h) in both_halves(LOWCOVER_WEST[:2]):
                o.append(rect(x, y, w, h, "url(#low)", f'stroke="#333" opacity="{0.35 if surge else 1}"'))
        if lvl == "F":
            for (x, y, w, h) in LOWCOVER_CENTRE:
                o.append(rect(x, y, w, h, "url(#low)", 'stroke="#333"'))
            for (cx, cy, _) in both_halves([(d[0], d[1], 0) for d in DRUMS_WEST]):
                o.append(f'<circle cx="{px(cx):.1f}" cy="{py(cy):.1f}" r="{3*S}" fill="#3c3c3c" stroke="#111"/>')
                if surge:
                    o.append(f'<circle cx="{px(cx):.1f}" cy="{py(cy):.1f}" r="{1.8*S}" fill="none" stroke="#ffcc33" stroke-width="2" stroke-dasharray="5 4"/>')
    for (x, y, w, h) in both_halves(LOWCOVER_WEST[2:]):
        o.append(rect(x, y, w, h, "url(#low)", 'stroke="#333"'))
    # gantry bridge
    if surge:
        o.append(rect(52, 72.3, 16, 3.4, "#e0a040", 'stroke="#7a4d00" stroke-width="1.5"'))
        o.append(rect(72, 72.3, 16, 3.4, "#e0a040", 'stroke="#7a4d00" stroke-width="1.5"'))
        for (x, y, w, h, tag) in SOLIDS_CENTRE:
            if tag == "B": o.append(rect(x, y, w, h, "#2b2b2b"))
        o.append(text(px(60), py(77), "GANTRY BRIDGE (-1 m)", 9, "bold"))
    else:
        o.append(rect(52, 72.5, 36, 3, "none", 'stroke="#b07020" stroke-width="1.2" stroke-dasharray="6 4"'))
        o.append(text(px(60), py(77), "bridge stowed overhead", 9, fill="#7a4d00"))
    o.append(text(px(70), py(67), "Valve\nTower", 9, fill="#fff"))
    # stairs
    for (x, y, w, h, lab) in both_halves(STAIRS_WEST):
        o.append(rect(x, y, w, h, "url(#stairs)", 'stroke="#333" stroke-width="1"'))
        o.append(f'<rect x="{px(x+w/2)-len(lab)*2.6:.1f}" y="{py(y+h/2)-6:.1f}" width="{len(lab)*5.2:.1f}" height="11" fill="#fff" opacity="0.85"/>')
        o.append(text(px(x + w/2), py(y + h/2), lab, 8, "bold"))
    # doors (closed ones get an X)
    for (x, y, w, h, kind) in both_halves(DOORS_WEST) + DOORS_CENTRE:
        closed = (kind == "main" and surge) or (kind == "shutter" and not surge)
        col = "#d32f2f" if closed else "#2e9e44"
        o.append(rect(x, y, w, h, col))
        if closed:
            o.append(f'<path d="M{px(x)-3} {py(y)-3} L{px(x+w)+3} {py(y+h)+3} M{px(x+w)+3} {py(y)-3} L{px(x)-3} {py(y+h)+3}" stroke="#d32f2f" stroke-width="2"/>')
    # crew station: the South Door hand chains (open by default; players can shut it)
    for (cx, cy) in STATION_CHAINS:
        o.append(f'<circle cx="{px(cx):.1f}" cy="{py(cy):.1f}" r="4" fill="#f2a900" stroke="#222" stroke-width="1.2"/>')
    o.append(f'<rect x="{px(74.2):.1f}" y="{py(49.6)-7:.1f}" width="66" height="13" fill="#fff" opacity="0.85"/>')
    o.append(text(px(74.2) + 33, py(49.6), "crew station", 8, "bold"))
    # labels
    for (x, y, w, h, l, lab) in areas:
        if not lab: continue
        cx, cy = x + w/2, y + h/2
        if lab == "PUMP HALL": cy = y + 26.5
        if lab.startswith("OUTFALL"): cy = 58.5
        if lab == "Container Dock": cx, cy = 87, 18.6
        if lab == "Basin Rim": cx, cy = 56, 54
        if lab == "Annex": cx, cy = (x + 5 if x < 70 else x + 15), y + 24
        if lab.startswith("SPAWN"): cx, cy = (4 if x < 70 else 136), 28
        if lab == "Apron": cx, cy = x + 8, y + 4.5
        if "Spillway" in lab and y == 62: cy = 64
        if "Spillway" in lab and y == 65: cy = 67
        if lab.startswith("Winch"): cx = x + 3.5
        o.append(text(px(cx), py(cy), lab, 10, "bold" if lab.isupper() else "normal"))
    o.append(text(px(24), py(10.5), "catwalk", 9)); o.append(text(px(116), py(10.5), "catwalk", 9))
    o.append(text(px(70), py(10), "crane\nmachinery", 9, fill="#fff"))
    o.append(text(px(70), py(4), "Crane Deck", 9))
    o.append(text(px(70), py(35.5), "Plaza", 9, "bold"))
    o.append(text(px(47), py(33), "Main\nDoor", 8)); o.append(text(px(93), py(33), "Main\nDoor", 8))
    o.append(text(px(70), py(21.5), "foyer", 8))
    o.append(text(px(23), py(73.5), "ledge", 8)); o.append(text(px(117), py(73.5), "ledge", 8))
    o.append(text(px(59), py(8), "buffers", 8))
    o.append(text(px(81), py(8), "buffers", 8))
    o.append(text(px(57), py(25.5) if not surge else py(25.5), "", 8))
    o.append(text(px(88), py(22), "gallery (sealed)" if not surge else "TURBINE GALLERY +3.5", 9, "bold" if surge else "normal"))
    o.append(text(px(70), py(29.2), "Booth", 8))
    # mirror line
    o.append(f'<line x1="{px(70)}" y1="{py(-3)}" x2="{px(70)}" y2="{py(83)}" stroke="#888" stroke-width="1" stroke-dasharray="2 6"/>')
    # sightlines
    for (a, b, lab) in SIGHT[state]:
        o.append(f'<line x1="{px(a[0]):.1f}" y1="{py(a[1]):.1f}" x2="{px(b[0]):.1f}" y2="{py(b[1]):.1f}" stroke="#e8590c" stroke-width="2" stroke-dasharray="7 4"/>')
        mx, my = (a[0]+b[0])/2, (a[1]+b[1])/2
        if lab == "51 m": mx = 48
        if lab == "36 m": mx = 42
        o.append(f'<rect x="{px(mx)-18:.1f}" y="{py(my)-16:.1f}" width="36" height="13" rx="3" fill="#fff" stroke="#e8590c"/>')
        o.append(text(px(mx), py(my)-9.5, lab, 9, "bold", "#e8590c"))
    # Groundstrike sites
    for (n, x, y, w, h) in SITES:
        o.append(rect(x, y, w, h, "none", 'stroke="#b0006a" stroke-width="3" stroke-dasharray="10 5"'))
        o.append(text(px(x + w) + 4, py(y) + 12, f"{n}", 10, "bold", "#b0006a", "start"))
        o.append(text(px(x + w) + 4, py(y) + 24, "site", 10, "bold", "#b0006a", "start"))
    # relays
    for (n, x, y) in RELAYS[state]:
        o.append(f'<circle cx="{px(x):.1f}" cy="{py(y):.1f}" r="13" fill="#1565c0" stroke="#fff" stroke-width="2"/>')
        o.append(text(px(x), py(y), n, 13, "bold", "#fff"))
    # legend
    ly = MY + H * S + 56
    lx = MX
    o.append(text(lx, ly - 12, "Elevation", 12, "bold", anchor="start"))
    names = {"U": "catwalks / crane", "G": "mezz / gallery", "F": "ground / hall", "S": "sluice rooms",
             "D": "container dock", "T": "spillway / basin"}
    for i, k in enumerate(["U", "G", "F", "S", "D", "T"]):
        x0 = lx + i * 150
        o.append(f'<rect x="{x0}" y="{ly}" width="18" height="14" fill="{LEVEL[k][1]}" stroke="#555"/>')
        o.append(text(x0 + 24, ly + 7, f"{LEVEL[k][0]} {names[k]}", 11, anchor="start"))
    o.append(f'<rect x="{lx+900}" y="{ly}" width="18" height="14" fill="#d5ecea" stroke="#555"/>')
    o.append(text(lx + 924, ly + 7, "-2.5 m tunnel ledge", 11, anchor="start"))
    ly2 = ly + 32
    items = [
        ('<rect x="{x}" y="{y}" width="18" height="14" fill="#2b2b2b"/>', "full cover / wall"),
        ('<rect x="{x}" y="{y}" width="18" height="14" fill="#6b5440"/>', "containers (dock)"),
        ('<rect x="{x}" y="{y}" width="18" height="14" fill="url(#low)" stroke="#333"/>', "low cover 1.0-1.2 m"),
        ('<rect x="{x}" y="{y}" width="18" height="14" fill="url(#stairs)" stroke="#333"/>', "stairs (from>to)"),
        ('<rect x="{x}" y="{y}" width="18" height="14" fill="#2e9e44"/>', "open door"),
        ('<rect x="{x}" y="{y}" width="18" height="14" fill="#d32f2f"/><path d="M{x} {y} l18 14 M{x} {y14} l18 -14" stroke="#fff" stroke-width="1.5"/>', "closed / sealed"),
        ('<rect x="{x}" y="{y}" width="18" height="14" fill="url(#water)" stroke="#555"/>', "flooded 1.1 m"),
    ]
    for i, (shape, lab) in enumerate(items):
        x0 = lx + i * 150
        o.append(shape.format(x=x0, y=ly2, y14=ly2 + 14))
        o.append(text(x0 + 24, ly2 + 7, lab, 11, anchor="start"))
    ly3 = ly2 + 32
    o.append(f'<circle cx="{lx+9}" cy="{ly3+7}" r="9" fill="#1565c0"/>')
    o.append(text(lx + 24, ly3 + 7, "Relay point (" + ("after the Shift" if surge else "Calm") + ")", 11, anchor="start"))
    o.append(f'<rect x="{lx+300}" y="{ly3}" width="18" height="14" fill="none" stroke="#b0006a" stroke-width="2.5" stroke-dasharray="5 3"/>')
    o.append(text(lx + 324, ly3 + 7, "Groundstrike site (defenders East)", 11, anchor="start"))
    o.append(f'<line x1="{lx+600}" y1="{ly3+7}" x2="{lx+630}" y2="{ly3+7}" stroke="#e8590c" stroke-width="2" stroke-dasharray="7 4"/>')
    o.append(text(lx + 636, ly3 + 7, "key sightline", 11, anchor="start"))
    o.append(f'<circle cx="{lx+789}" cy="{ly3+7}" r="5" fill="#f2a900" stroke="#222" stroke-width="1.2"/>')
    o.append(text(lx + 804, ly3 + 7, "crew station (hand chain)", 11, anchor="start"))
    o.append(f'<line x1="{px(120)}" y1="{ly3+7}" x2="{px(140)}" y2="{ly3+7}" stroke="#222" stroke-width="3"/>')
    o.append(text(px(130), ly3 - 4, "20 m", 11, "bold"))
    o.append("</svg>")
    return "\n".join(o)

def section():
    """Cross-section at x = 70 (centre line), north (ocean) on the left."""
    sx, sz = 10, 18  # px per metre horizontally / vertically
    vw, vh = 80 * sx + 160, 18 * sz + 130
    z0 = 60 + 13 * sz  # y pixel of elevation 0
    def X(y): return 60 + y * sx
    def Z(z): return z0 - z * sz
    o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{vw}" height="{vh}" viewBox="0 0 {vw} {vh}">',
         f'<rect width="{vw}" height="{vh}" fill="#fff"/>',
         '<defs><pattern id="st" width="6" height="6" patternUnits="userSpaceOnUse"><path d="M0 3 H6" stroke="#555"/></pattern></defs>',
         text(20, 24, "TIDEWALL — cross-section through the centre (x = 70), north/ocean on the left", 16, "bold", anchor="start")]
    def slab(y0, y1, z, col, lab, below=0.6):
        o.append(f'<rect x="{X(y0)}" y="{Z(z)}" width="{(y1-y0)*sx}" height="{below*sz}" fill="{col}" stroke="#444"/>')
        if lab: o.append(text(X((y0+y1)/2), Z(z) - 9, lab, 10))
    o.append(f'<rect x="{X(-6)}" y="{Z(-3.2)}" width="{6*sx}" height="{1.8*sz}" fill="#5b86b0"/>')
    o.append(text(X(-3), Z(-4.2), "ocean", 10, fill="#fff"))
    slab(0, 20, -2, LEVEL["D"][1], "dock -2")
    slab(2, 17, 7, LEVEL["U"][1], "")
    o.append(text(X(15), Z(7) - 9, "crane deck +7", 10))
    o.append(f'<rect x="{X(7)}" y="{Z(11)}" width="{6*sx}" height="{3.4*sz}" fill="#3c3c3c"/>')
    o.append(text(X(10), Z(9.5), "crane mach.", 9, fill="#fff"))
    o.append(f'<rect x="{X(17)}" y="{Z(7)}" width="{7*sx}" height="{7*sz}" fill="url(#st)" stroke="#333"/>')
    o.append(f'<rect x="{X(17)}" y="{Z(3.5)}" width="{7*sx}" height="{0.3*sz}" fill="#333"/>')
    o.append(text(X(20.5), Z(5.2), "North", 9)); o.append(text(X(20.5), Z(1.8), "Stairs", 9))
    o.append(text(X(20.5), Z(3.5) + 14, "landing +3.5", 8, fill="#333"))
    slab(24, 52, 0, LEVEL["F"][1], "")
    o.append(text(X(46), Z(0) - 9, "pump hall floor 0", 10))
    o.append(f'<rect x="{X(24)}" y="{Z(12)}" width="{28*sx}" height="{12*sz}" fill="none" stroke="#666" stroke-width="2"/>')
    o.append(text(X(38), Z(11), "hall roof 12 m", 9, fill="#666"))
    slab(24, 27, 3.5, LEVEL["G"][1], "")
    o.append(text(X(29), Z(3.5) - 9, "gallery +3.5", 10, anchor="start"))
    o.append(f'<rect x="{X(35)}" y="{Z(5)}" width="{6*sx}" height="{5*sz}" fill="none" stroke="#888" stroke-dasharray="4 3"/>')
    o.append(text(X(38), Z(2.5), "drums behind\n(x 60 / 80)", 9, fill="#666"))
    slab(52, 56, 0, LEVEL["F"][1], "rim 0")
    slab(56, 80, -4, LEVEL["T"][1], "")
    o.append(text(X(68), Z(-4) + 20, "outfall basin floor -4 (tower stands y 60-80)", 10))
    o.append(f'<rect x="{X(56)}" y="{Z(-2.9)}" width="{24*sx}" height="{1.1*sz}" fill="#3f7fbf" fill-opacity="0.35"/>')
    o.append(text(X(56.3), Z(-2.9) - 8, "water -2.9 (Surge)", 8, fill="#123", anchor="start"))
    o.append(f'<rect x="{X(72.5)}" y="{Z(-1)}" width="{3*sx}" height="{0.3*sz}" fill="#e0a040" stroke="#7a4d00"/>')
    o.append(f'<rect x="{X(72.5)}" y="{Z(9)}" width="{3*sx}" height="{0.3*sz}" fill="none" stroke="#b07020" stroke-dasharray="4 3"/>')
    o.append(text(X(74), Z(9) - 8, "bridge stowed (Calm)", 9))
    o.append(f'<rect x="{X(60)}" y="{Z(6)}" width="{20*sx}" height="{10*sz}" fill="#2b2b2b"/>')
    o.append(f'<rect x="{X(72.5)}" y="{Z(1.5)}" width="{3*sx}" height="{2.8*sz}" fill="#fff" stroke="#2b2b2b"/>')
    o.append(text(X(66), Z(3), "Valve Tower (x 68-72)", 9, fill="#fff"))
    o.append(text(X(66), Z(1.5), "bridge passes through a gate", 8, fill="#ddd"))
    o.append(f'<rect x="{X(72.5)}" y="{Z(-1)}" width="{3*sx}" height="{0.3*sz}" fill="#e0a040" stroke="#7a4d00"/>')
    o.append(text(X(74), Z(-1) + 14, "bridge -1 (Surge)", 9, fill="#fff"))
    for z in (-4, -2.5, -2, -1, 0, 3.5, 7, 12):
        o.append(f'<line x1="{X(-6)}" y1="{Z(z)}" x2="{X(81)}" y2="{Z(z)}" stroke="#ccc" stroke-dasharray="2 4"/>')
        o.append(text(X(81) + 6, Z(z), f"{z:+g} m", 10, anchor="start", fill="#666"))
    o.append(text(X(0), vh - 30, "N (ocean)", 11, "bold", anchor="start"))
    o.append(text(X(80), vh - 30, "S (city)", 11, "bold", anchor="end"))
    o.append("</svg>")
    return "\n".join(o)

if __name__ == "__main__":
    import sys
    if "--check" in sys.argv:
        bad = False
        for name, (d, a, b) in check_sightlines().items():
            flag = "OK " if d <= CAP else "OVER"
            bad |= d > CAP
            print(f"{flag} {name}: longest clear line {d:.1f} m  {a} -> {b}" if a else f"OK  {name}: nothing over 35 m", flush=True)
        exp = spawn_exposure()
        print(("OVER" if exp else "OK ") + f" spawn halls: {len(exp)} clear lines from outside into the inner spawn area")
        for e in exp[:5]: print("   ", e)
        sys.exit(1 if bad or exp else 0)
    for st in ("calm", "surge"):
        with open(os.path.join(OUT, f"tidewall-{st}.svg"), "w") as f:
            f.write(build(st))
    with open(os.path.join(OUT, "tidewall-section.svg"), "w") as f:
        f.write(section())
    print("wrote", OUT)
