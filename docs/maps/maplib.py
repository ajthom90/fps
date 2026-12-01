#!/usr/bin/env python3
"""Shared tools for STORMGLASS map layout documents.

Each map has a small data script (for example `lanternfall/lanternfall.py`) that
describes its blockout as shapes on a top-down plan, then calls `Map.main()`:

    python3 lanternfall.py           writes the top-down and cross-section SVGs
    python3 lanternfall.py --check   runs the sightline and spawn checks

All numbers are metres in map space: x runs west to east, y runs north to south,
and the origin is the north-west corner. Shapes are rectangles `R(x, y, w, h)`,
circles `C(cx, cy, r)` or polygons `P((x, y), ...)`.

Symmetry: a map is `mirror` (mirrored across the vertical centre line, x -> W - x)
or `rot` (point-symmetric, rotated 180 degrees about the centre). Anything added
with `twin=True` (the default) is also added as its symmetric twin.

The check (`--check`) is 2D, like Tidewall's. Each *sight zone* is a set of
walkable shapes on one level (plus any open air a line can cross). The zone is
rasterised at 0.25 m; everything outside the zone and inside its solids blocks
sight. From every standable point on a 0.5 m grid (at least one capsule radius,
0.42 m, from any wall) it casts 720 rays and reports the longest clear line that
ends on standable ground (the check fails within 1 m of the cap, to cover grid
error). It also traces every line from outside each spawn's
damage zone to its spawn points. It needs only Python 3 and numpy, and is a
guide: graybox line traces in the editor are the real test.
"""
import math, os, sys

CAP = 55.0          # longest allowed clear line (DESIGN.md weapon classes: long range ends at 55 m)
CAPSULE = 0.42      # player capsule radius
CELL = 0.25         # raster size for the check
MARGIN = 1.0        # the check fails within this much of the cap, to cover grid and ray-spacing error
OPEN_AT = 30.0      # informational: the check reports the share of sight rays at least this long ("openness")


# ----------------------------------------------------------------------------- shapes
def R(x, y, w, h): return ("r", float(x), float(y), float(w), float(h))
def C(cx, cy, r): return ("c", float(cx), float(cy), float(r))
def P(*pts): return ("p", tuple((float(a), float(b)) for a, b in pts))


def bbox(s):
    if s[0] == "r": return s[1], s[2], s[1] + s[3], s[2] + s[4]
    if s[0] == "c": return s[1] - s[3], s[2] - s[3], s[1] + s[3], s[2] + s[3]
    xs = [p[0] for p in s[1]]; ys = [p[1] for p in s[1]]
    return min(xs), min(ys), max(xs), max(ys)


def centre(s):
    x0, y0, x1, y1 = bbox(s)
    return (x0 + x1) / 2, (y0 + y1) / 2


# ----------------------------------------------------------------------------- map
class Map:
    def __init__(self, name, W, H, sym="mirror", scale=8, note="", twin_words=None, out=None):
        self.name, self.W, self.H, self.sym, self.S = name, W, H, sym, scale
        self.note = note
        self.twin_words = twin_words or [("West", "East")]
        self.out = out or os.path.dirname(os.path.abspath(sys.argv[0]))   # map scripts pass out=their own folder
        self.levels = {}          # key: (elevation label, fill, legend text)
        self.level_order = []
        self.states = []          # [(key, title)]
        self.items = []           # drawable things
        self.zones = []
        self.sections = []
        self.bands = []           # out-of-bounds edge bands: (side, colour, text)
        self.legend_extra = []

    # ------------------------------------------------------------- symmetry
    def tp(self, x, y):
        if self.sym == "mirror": return self.W - x, y
        if self.sym == "rot": return self.W - x, self.H - y
        return x, y

    def tf(self, s):
        if s[0] == "r":
            x0, y0 = self.tp(s[1], s[2]); x1, y1 = self.tp(s[1] + s[3], s[2] + s[4])
            return R(min(x0, x1), min(y0, y1), abs(x1 - x0), abs(y1 - y0))
        if s[0] == "c":
            x, y = self.tp(s[1], s[2]); return C(x, y, s[3])
        return P(*[self.tp(*p) for p in s[1]])

    def tlabel(self, t):
        if not t: return t
        for a, b in self.twin_words:
            if a in t: return t.replace(a, b)
            if b in t: return t.replace(b, a)
        return t

    def _twin(self, item):
        it = dict(item)
        for k in ("shape",):
            if k in it: it[k] = self.tf(it[k])
        for k in ("a", "b", "at"):
            if it.get(k) is not None: it[k] = self.tp(*it[k])
        if "text" in it: it["text"] = self.tlabel(it["text"])
        if "shapes" in it: it["shapes"] = [self.tf(s) for s in it["shapes"]]
        if it.get("ends") in ("lo", "hi"):                      # a twinned stair's ends swap if its run axis flips
            x0, y0, x1, y1 = bbox(item["shape"])
            if self.sym == "rot" or x1 - x0 >= y1 - y0: it["ends"] = {"lo": "hi", "hi": "lo"}[it["ends"]]
        return it

    def _add(self, item, twin):
        item.setdefault("states", None)
        self.items.append(item)
        if twin and self.sym:
            self.items.append(self._twin(item))

    # ------------------------------------------------------------- content
    def level(self, key, elev, fill, legend):
        self.levels[key] = (elev, fill, legend); self.level_order.append(key)

    def state(self, key, title):
        self.states.append((key, title))

    def band(self, side, colour, text):
        self.bands.append((side, colour, text))

    def area(self, shape, lvl, text="", twin=True, states=None, ghost=None, at=None, size=10):
        """Walkable floor. `ghost`: states in which it is drawn faded and dashed (closed or not yet there)."""
        self._add(dict(t="area", shape=shape, lvl=lvl, text=text, states=states, ghost=ghost, at=at, size=size), twin)

    def solid(self, shape, tags, twin=True, states=None, kind="wall", lvl=None, over_stair=False):
        """Full-height sight blocker. `tags`: the sight zones it blocks. `kind` sets only the drawing: wall, box, glass, cloth, machine, bldg, or none (not drawn).
        Level keys and tags are single characters. `over_stair`: the solid stands above a stair that passes under it
        (a wall over a stair's lower end), so the stair check ignores it."""
        self._add(dict(t="solid", shape=shape, tags=tags, states=states, kind=kind, lvl=lvl or tags[0], over=over_stair), twin)

    def low(self, shape, lvl, twin=True, states=None):
        self._add(dict(t="low", shape=shape, lvl=lvl, states=states), twin)

    def stair(self, shape, text, twin=True, states=None, lvls=None, ends="both"):
        """A stair; `text` gives from>to. For the stair check: `lvls` lists the level keys it touches (solids
        tagged only for other levels are ignored); `ends` says which ends are walked onto along the run
        ("both", "lo" or "hi" for the low- or high-coordinate end, "none" when both are entered from the side)."""
        self._add(dict(t="stair", shape=shape, text=text, states=states, lvls=lvls, ends=ends), twin)

    def door(self, shape, open_in=None, twin=True, kind="door", tags=""):
        """A door or shutter. `open_in`: the states it is open in (None = always open). With `tags`,
        a closed door blocks those sight zones in the check, like a solid."""
        self._add(dict(t="door", shape=shape, open_in=open_in, kind=kind, tags=tags), twin)

    def overlay(self, shape, kind, states=None, twin=True, lvl=None):
        """water, mist, hazard, light (emergency light pool), void (open drop)."""
        self._add(dict(t="overlay", shape=shape, kind=kind, states=states, lvl=lvl), twin)

    def backdrop(self, shape, fill):
        """Drawn under everything (for example a dome outline). Not part of any check."""
        self._add(dict(t="backdrop", shape=shape, fill=fill), False)

    def label(self, x, y, text, size=9, twin=True, states=None, bold=False, fill="#222"):
        self._add(dict(t="label", at=(x, y), text=text, size=size, states=states, bold=bold, fill=fill), twin)

    def relay(self, name, x, y, states=None, twin=False):
        self._add(dict(t="relay", at=(x, y), text=name, states=states), twin)

    def site(self, name, shape, states=None, twin=False, colour="#b0006a"):
        self._add(dict(t="site", shape=shape, text=name, states=states, colour=colour), twin)

    def spawnpts(self, shape, text="spawn", twin=True, states=None):
        self._add(dict(t="spawn", shape=shape, text=text, states=states), twin)

    def sight(self, a, b, text, states=None, twin=False, at=None):
        self._add(dict(t="sight", a=a, b=b, text=text, states=states, at=at), twin)

    def zone(self, name, walk, states=None, region=None, tags="", extra=None, spawn=None, damage=None,
             twin=True, step=0.5):
        """A sight zone checked by --check. `walk`: standable shapes. `region`: where a line may pass
        (defaults to walk). Solids with any character of `tags` block it, plus `extra` solids."""
        def tw(lst):
            lst = list(lst or [])
            return lst + [self.tf(s) for s in lst] if (twin and self.sym) else lst
        self.zones.append(dict(name=name, walk=tw(walk), region=tw(region if region is not None else walk),
                               tags=tags, extra=tw(extra), spawn=tw(spawn), damage=tw(damage),
                               states=states, step=step))

    def legend(self, svg_shape, text):
        self.legend_extra.append((svg_shape, text))

    def live(self, it, state):
        return it["states"] is None or state in it["states"]

    # ------------------------------------------------------------- drawing
    def px(self, x): return 40 + x * self.S
    def py(self, y): return 112 + y * self.S

    def svg_shape(self, s, attrs):
        S = self.S
        if s[0] == "r":
            return f'<rect x="{self.px(s[1]):.1f}" y="{self.py(s[2]):.1f}" width="{s[3]*S:.1f}" height="{s[4]*S:.1f}" {attrs}/>'
        if s[0] == "c":
            return f'<circle cx="{self.px(s[1]):.1f}" cy="{self.py(s[2]):.1f}" r="{s[3]*S:.1f}" {attrs}/>'
        pts = " ".join(f"{self.px(a):.1f},{self.py(b):.1f}" for a, b in s[1])
        return f'<polygon points="{pts}" {attrs}/>'

    def build(self, state, title):
        S, W, H = self.S, self.W, self.H
        o = []
        vw, vh = 80 + W * S, 112 + H * S + 170
        o.append(f'<svg xmlns="http://www.w3.org/2000/svg" width="{vw}" height="{vh}" viewBox="0 0 {vw} {vh}">')
        o.append(DEFS)
        o.append(f'<rect width="{vw}" height="{vh}" fill="#ffffff"/>')
        o.append(text(40, 24, f"{self.name} — top-down, {title}", 18, "bold", anchor="start"))
        o.append(text(40, 44, self.note, 12, anchor="start", fill="#444"))
        for side, col, t in self.bands:
            if side == "N":
                o.append(f'<rect x="{self.px(0)}" y="{self.py(-3)}" width="{W*S}" height="{3*S}" fill="{col}"/>')
                o.append(text(self.px(W / 2), self.py(-1.5), t, 11, fill="#fff"))
            if side == "S":
                o.append(f'<rect x="{self.px(0)}" y="{self.py(H)}" width="{W*S}" height="{3*S}" fill="{col}"/>')
                o.append(text(self.px(W / 2), self.py(H + 1.5), t, 11, fill="#fff"))
        o.append(f'<rect x="{self.px(0)}" y="{self.py(0)}" width="{W*S}" height="{H*S}" fill="#f4f1ea" stroke="#999"/>')
        ty = self.py(-3 if any(b[0] == "N" for b in self.bands) else 0)
        for t in range(0, int(W) + 1, 10):
            o.append(f'<line x1="{self.px(t)}" y1="{ty-6}" x2="{self.px(t)}" y2="{ty}" stroke="#666"/>')
            o.append(text(self.px(t), ty - 12, str(t), 9, fill="#666"))
        for t in range(0, int(H) + 1, 10):
            o.append(f'<line x1="{self.px(0)-6}" y1="{self.py(t)}" x2="{self.px(0)}" y2="{self.py(t)}" stroke="#666"/>')
            o.append(text(self.px(0) - 10, self.py(t), str(t), 9, fill="#666", anchor="end"))
        live = [it for it in self.items if self.live(it, state)]
        for it in live:
            if it["t"] == "backdrop":
                o.append(self.svg_shape(it["shape"], f'fill="{it["fill"]}" stroke="#999" stroke-dasharray="4 3"'))
        for lvl in self.level_order:
            for it in live:
                if it["t"] == "area" and it["lvl"] == lvl:
                    ghost = it["ghost"] and state in it["ghost"]
                    extra = ' fill-opacity="0.3" stroke-dasharray="4 3"' if ghost else ""
                    o.append(self.svg_shape(it["shape"], f'fill="{self.levels[lvl][1]}" stroke="#555" stroke-width="1"{extra}'))
            for it in live:
                if it["t"] == "overlay" and (it["lvl"] or "") == lvl:
                    o.append(self.svg_shape(it["shape"], OVERLAY[it["kind"]]))
            for it in live:
                if it["t"] == "low" and it["lvl"] == lvl:
                    o.append(self.svg_shape(it["shape"], 'fill="url(#low)" stroke="#333"'))
            for it in live:
                if it["t"] == "solid" and it["lvl"] == lvl and SOLID[it["kind"]]:
                    o.append(self.svg_shape(it["shape"], SOLID[it["kind"]]))
        for it in live:
            if it["t"] == "overlay" and not it["lvl"]:
                o.append(self.svg_shape(it["shape"], OVERLAY[it["kind"]]))
        for it in live:
            if it["t"] == "spawn":
                o.append(self.svg_shape(it["shape"], 'fill="url(#spawn)" stroke="#2e7d32" stroke-width="1.2"'))
        for it in live:
            if it["t"] == "stair":
                s = it["shape"]; cx, cy = centre(s); lab = it["text"]
                o.append(self.svg_shape(s, 'fill="url(#stairs)" stroke="#333" stroke-width="1"'))
                if lab:
                    o.append(f'<rect x="{self.px(cx)-len(lab)*2.6:.1f}" y="{self.py(cy)-6:.1f}" width="{len(lab)*5.2:.1f}" height="11" fill="#fff" opacity="0.85"/>')
                    o.append(text(self.px(cx), self.py(cy), lab, 8, "bold"))
        for it in self.items:
            if it["t"] != "door": continue
            closed = it["open_in"] is not None and state not in it["open_in"]
            s = it["shape"]
            o.append(self.svg_shape(s, f'fill="{"#d32f2f" if closed else "#2e9e44"}"'))
            if closed:
                x0, y0, x1, y1 = bbox(s)
                o.append(f'<path d="M{self.px(x0)-3} {self.py(y0)-3} L{self.px(x1)+3} {self.py(y1)+3} M{self.px(x1)+3} {self.py(y0)-3} L{self.px(x0)-3} {self.py(y1)+3}" stroke="#d32f2f" stroke-width="2"/>')
        for it in live:
            if it["t"] == "area" and it["text"]:
                cx, cy = it["at"] or centre(it["shape"])
                o.append(text(self.px(cx), self.py(cy), it["text"], it["size"], "bold" if it["text"].isupper() else "normal"))
            if it["t"] == "label":
                o.append(text(self.px(it["at"][0]), self.py(it["at"][1]), it["text"], it["size"], "bold" if it["bold"] else "normal", it["fill"]))
        for it in live:
            if it["t"] == "sight":
                a, b = it["a"], it["b"]
                o.append(f'<line x1="{self.px(a[0]):.1f}" y1="{self.py(a[1]):.1f}" x2="{self.px(b[0]):.1f}" y2="{self.py(b[1]):.1f}" stroke="#e8590c" stroke-width="2" stroke-dasharray="7 4"/>')
                mx, my = it["at"] or ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
                wl = 8 + 6 * len(it["text"])
                o.append(f'<rect x="{self.px(mx)-wl/2:.1f}" y="{self.py(my)-16:.1f}" width="{wl}" height="13" rx="3" fill="#fff" stroke="#e8590c"/>')
                o.append(text(self.px(mx), self.py(my) - 9.5, it["text"], 9, "bold", "#e8590c"))
        for it in live:
            if it["t"] == "site":
                x0, y0, x1, y1 = bbox(it["shape"])
                o.append(self.svg_shape(it["shape"], f'fill="none" stroke="{it["colour"]}" stroke-width="3" stroke-dasharray="10 5"'))
                o.append(text(self.px(x0) + 3, self.py(y0) - 7, it["text"], 10, "bold", it["colour"], "start"))
        for it in live:
            if it["t"] == "relay":
                x, y = it["at"]
                o.append(f'<circle cx="{self.px(x):.1f}" cy="{self.py(y):.1f}" r="12" fill="#1565c0" stroke="#fff" stroke-width="2"/>')
                o.append(text(self.px(x), self.py(y), it["text"], 12, "bold", "#fff"))
        if self.sym == "mirror":
            o.append(f'<line x1="{self.px(W/2)}" y1="{self.py(0)}" x2="{self.px(W/2)}" y2="{self.py(H)}" stroke="#888" stroke-width="1" stroke-dasharray="2 6"/>')
        if self.sym == "rot":
            o.append(f'<circle cx="{self.px(W/2)}" cy="{self.py(H/2)}" r="4" fill="none" stroke="#888"/>')
        o.extend(self.legend_svg(state, vw, 112 + H * S + 40))
        o.append("</svg>")
        return "\n".join(o)

    def legend_svg(self, state, vw, ly):
        o = [text(40, ly, "Elevation", 12, "bold", anchor="start")]
        ly += 12
        per_row = max(1, int((vw - 80) // 175))
        for i, k in enumerate(self.level_order):
            x0 = 40 + (i % per_row) * 175; y0 = ly + (i // per_row) * 22
            o.append(f'<rect x="{x0}" y="{y0}" width="18" height="14" fill="{self.levels[k][1]}" stroke="#555"/>')
            o.append(text(x0 + 24, y0 + 7, f"{self.levels[k][0]} {self.levels[k][2]}", 11, anchor="start"))
        ly += ((len(self.level_order) - 1) // per_row + 1) * 22 + 8
        items = [('<rect x="{x}" y="{y}" width="18" height="14" fill="#2b2b2b"/>', "full cover / wall"),
                 ('<rect x="{x}" y="{y}" width="18" height="14" fill="url(#low)" stroke="#333"/>', "low cover 1.0-1.2 m"),
                 ('<rect x="{x}" y="{y}" width="18" height="14" fill="url(#stairs)" stroke="#333"/>', "stairs (from>to)"),
                 ('<rect x="{x}" y="{y}" width="18" height="14" fill="#2e9e44"/>', "open door"),
                 ('<rect x="{x}" y="{y}" width="18" height="14" fill="#d32f2f"/><path d="M{x} {y} l18 14 M{x} {y14} l18 -14" stroke="#fff" stroke-width="1.5"/>', "closed / sealed"),
                 ('<rect x="{x}" y="{y}" width="18" height="14" fill="url(#spawn)" stroke="#2e7d32"/>', "spawn points"),
                 ('<line x1="{x}" y1="{y7}" x2="{x18}" y2="{y7}" stroke="#e8590c" stroke-width="2" stroke-dasharray="7 4"/>', "key sightline")]
        if any(it["t"] == "relay" for it in self.items):
            items.append(('<circle cx="{x9}" cy="{y7}" r="8" fill="#1565c0"/>', "relay point"))
        items += self.legend_extra
        for i, (shape, lab) in enumerate(items):
            x0 = 40 + (i % per_row) * 175; y0 = ly + (i // per_row) * 22
            o.append(shape.format(x=x0, y=y0, y14=y0 + 14, x9=x0 + 9, y7=y0 + 7, x18=x0 + 18))
            o.append(text(x0 + 24, y0 + 7, lab, 11, anchor="start"))
        y0 = ly + ((len(items) - 1) // per_row) * 22 + 7
        x1 = self.px(self.W); x0 = x1 - 20 * self.S
        o.append(f'<line x1="{x0}" y1="{y0+24}" x2="{x1}" y2="{y0+24}" stroke="#222" stroke-width="3"/>')
        o.append(text((x0 + x1) / 2, y0 + 12, "20 m", 11, "bold"))
        return o

    # ------------------------------------------------------------- sections
    def section(self, fname, title, length, zmin, zmax, elems, left="", right="", levels=None, sx=10, sz=16):
        self.sections.append((fname, title, length, zmin, zmax, elems, left, right, levels, sx, sz))

    def build_section(self, title, length, zmin, zmax, elems, left, right, levels, sx, sz):
        vw = int(length * sx + 200); vh = int((zmax - zmin) * sz + 140)
        def X(a): return 60 + a * sx
        def Z(z): return 70 + (zmax - z) * sz
        o = [f'<svg xmlns="http://www.w3.org/2000/svg" width="{vw}" height="{vh}" viewBox="0 0 {vw} {vh}">', DEFS,
             f'<rect width="{vw}" height="{vh}" fill="#fff"/>', text(20, 24, title, 16, "bold", anchor="start")]
        for z in (levels or []):
            o.append(f'<line x1="{X(0)}" y1="{Z(z)}" x2="{X(length)}" y2="{Z(z)}" stroke="#ccc" stroke-dasharray="2 4"/>')
            o.append(text(X(length) + 6, Z(z), f"{z:+g} m", 10, anchor="start", fill="#666"))
        for e in elems:
            k = e[0]
            if k == "slab":      # (slab, a0, a1, z, fill, label)
                _, a0, a1, z, fill, lab = e
                o.append(f'<rect x="{X(a0)}" y="{Z(z)}" width="{(a1-a0)*sx}" height="{0.6*sz}" fill="{fill}" stroke="#444"/>')
                if lab: o.append(text(X((a0 + a1) / 2), Z(z) - 9, lab, 10))
            elif k == "block":   # (block, a0, a1, z0, z1, fill, label, label colour)
                _, a0, a1, z0, z1, fill, lab, tc = e
                o.append(f'<rect x="{X(a0)}" y="{Z(z1)}" width="{(a1-a0)*sx}" height="{(z1-z0)*sz}" fill="{fill}" stroke="#333"/>')
                if lab: o.append(text(X((a0 + a1) / 2), Z((z0 + z1) / 2), lab, 9, fill=tc))
            elif k == "outline": # (outline, a0, a1, z0, z1, label)
                _, a0, a1, z0, z1, lab = e
                o.append(f'<rect x="{X(a0)}" y="{Z(z1)}" width="{(a1-a0)*sx}" height="{(z1-z0)*sz}" fill="none" stroke="#666" stroke-width="2" stroke-dasharray="6 3"/>')
                if lab: o.append(text(X((a0 + a1) / 2), Z(z1) + 12, lab, 9, fill="#666"))
            elif k == "band":    # (band, a0, a1, z0, z1, fill, opacity, label)
                _, a0, a1, z0, z1, fill, op, lab = e
                o.append(f'<rect x="{X(a0)}" y="{Z(z1)}" width="{(a1-a0)*sx}" height="{(z1-z0)*sz}" fill="{fill}" fill-opacity="{op}"/>')
                if lab: o.append(text(X(a0) + 4, Z(z1) - 7, lab, 9, fill="#123", anchor="start"))
            elif k == "stair":   # (stair, a0, a1, z0, z1)
                _, a0, a1, z0, z1 = e
                o.append(f'<polygon points="{X(a0)},{Z(z0)} {X(a1)},{Z(z1)} {X(a1)},{Z(z1)+5} {X(a0)},{Z(z0)+5}" fill="url(#stairs)" stroke="#333"/>')
            elif k == "text":    # (text, a, z, label)
                o.append(text(X(e[1]), Z(e[2]), e[3], 9))
        o.append(text(X(0), vh - 24, left, 11, "bold", anchor="start"))
        o.append(text(X(length), vh - 24, right, 11, "bold", anchor="end"))
        o.append("</svg>")
        return "\n".join(o)

    # ------------------------------------------------------------- output
    def write(self):
        base = self.name.lower().replace(" ", "-")
        names = []
        for key, title in self.states:
            fn = os.path.join(self.out, f"{base}-{key}.svg")
            with open(fn, "w") as f: f.write(self.build(key, title))
            names.append(fn)
        for (fname, *rest) in self.sections:
            fn = os.path.join(self.out, fname)
            with open(fn, "w") as f: f.write(self.build_section(*rest))
            names.append(fn)
        print("wrote", *[os.path.basename(n) for n in names])

    def main(self):
        if "--check" in sys.argv:
            only = sys.argv[sys.argv.index("--only") + 1] if "--only" in sys.argv else None
            sys.exit(0 if run_check(self, only) else 1)
        self.write()


# ----------------------------------------------------------------------------- check
def _raster(shapes, nx, ny, np, touch=False):
    """Cells whose centre is inside a shape; with touch=True, cells the shape overlaps at all
    (centre or any corner), so thin overlaps such as a chicane are never lost."""
    if touch:
        m = np.zeros((ny, nx), bool)
        for ox, oy in ((0, 0), (-.49, -.49), (.49, -.49), (-.49, .49), (.49, .49)):
            m |= _raster_at(shapes, nx, ny, np, ox, oy)
        return m
    return _raster_at(shapes, nx, ny, np, 0, 0)


def _raster_at(shapes, nx, ny, np, ox, oy):
    m = np.zeros((ny, nx), bool)
    ys = (np.arange(ny) - 0.5 + oy) * CELL; xs = (np.arange(nx) - 0.5 + ox) * CELL   # cell i covers [(i-1), i) * CELL: one pad cell each side
    for s in shapes:
        x0, y0, x1, y1 = bbox(s)
        c0, c1 = max(0, int(x0 / CELL) - 1), min(nx, int(x1 / CELL) + 2)
        r0, r1 = max(0, int(y0 / CELL) - 1), min(ny, int(y1 / CELL) + 2)
        if c0 >= c1 or r0 >= r1: continue
        X, Y = np.meshgrid(xs[c0:c1], ys[r0:r1])
        if s[0] == "r":
            inside = (X >= s[1]) & (X <= s[1] + s[3]) & (Y >= s[2]) & (Y <= s[2] + s[4])
        elif s[0] == "c":
            inside = (X - s[1]) ** 2 + (Y - s[2]) ** 2 <= s[3] ** 2
        else:
            pts = s[1]; inside = np.zeros(X.shape, bool)
            for i in range(len(pts)):
                (ax, ay), (bx, by) = pts[i], pts[(i + 1) % len(pts)]
                cond = (ay > Y) != (by > Y)
                with np.errstate(divide="ignore", invalid="ignore"):
                    xint = ax + (Y - ay) * (bx - ax) / (by - ay)
                inside ^= cond & (X < xint)
        m[r0:r1, c0:c1] |= inside
    return m


def _chebyshev(blocked, np, kmax=60):
    """Chebyshev distance (in cells) to the nearest blocked cell, capped at kmax."""
    d = np.where(blocked, 0, kmax).astype(np.int32)
    f = blocked.copy()
    for k in range(1, kmax):
        g = f.copy()
        g[1:, :] |= f[:-1, :]; g[:-1, :] |= f[1:, :]
        h = g.copy()
        h[:, 1:] |= g[:, :-1]; h[:, :-1] |= g[:, 1:]
        new = h & ~f
        if not new.any(): break
        d[new] = k
        f = h
    return d


class _Grid:
    def __init__(self, m, zone, state, np):
        self.np = np
        nx, ny = int(math.ceil(m.W / CELL)) + 2, int(math.ceil(m.H / CELL)) + 2   # plus one pad cell on each side
        self.nx, self.ny = nx, ny
        solids = [it["shape"] for it in m.items if it["t"] == "solid" and m.live(it, state)
                  and any(c in it["tags"] for c in zone["tags"])] + zone["extra"]
        solids += [it["shape"] for it in m.items if it["t"] == "door" and it["open_in"] is not None
                   and state not in it["open_in"] and any(c in it["tags"] for c in zone["tags"])]
        region = _raster(zone["region"], nx, ny, np)
        sol = _raster(solids, nx, ny, np, touch=True)
        blocked = ~region | sol
        blocked[0, :] = blocked[-1, :] = True; blocked[:, 0] = blocked[:, -1] = True   # pad cells only
        self.dist = _chebyshev(blocked, np) * CELL                 # metres, conservative
        walk = _raster(zone["walk"], nx, ny, np) & ~sol
        self.stand = walk & (self.dist >= CAPSULE + 0.5 * CELL)   # cell centre at least one capsule radius from a blocked cell
        self.dstand = _chebyshev(self.stand, np) * CELL            # distance to the nearest standable cell
        self.spawn = _raster(zone["spawn"], nx, ny, np) & self.stand if zone["spawn"] else None
        self.damage = _raster(zone["damage"], nx, ny, np) if zone["damage"] else np.zeros((ny, nx), bool)

    def points(self, mask, step):
        np = self.np
        k = max(1, int(round(step / CELL)))
        r, c = np.nonzero(mask)
        keep = (r % k == 0) & (c % k == 0)
        return np.stack([(c[keep] - 0.5) * CELL, (r[keep] - 0.5) * CELL], 1)

    def trace(self, O, Dv, maxlen):
        """March rays from O along unit directions Dv. Returns the distance to the first blocked cell
        (or maxlen)."""
        np = self.np
        K = len(O); t = np.zeros(K); done = np.zeros(K, bool)
        maxlen = np.broadcast_to(np.asarray(maxlen, float), (K,)).copy()
        idx = np.arange(K)
        for _ in range(4000):
            if len(idx) == 0: break
            p = O[idx] + Dv[idx] * t[idx, None]
            c = np.clip(np.floor(p[:, 0] / CELL).astype(int) + 1, 0, self.nx - 1)
            r = np.clip(np.floor(p[:, 1] / CELL).astype(int) + 1, 0, self.ny - 1)
            dd = self.dist[r, c]
            hit = dd <= 0
            t[idx] += np.where(hit, 0, np.maximum(dd - 1.5 * CELL, 0.5 * CELL))
            over = t[idx] >= maxlen[idx]
            t[idx[over]] = maxlen[idx[over]]
            idx = idx[~(hit | over)]
        return t

    def backoff(self, O, Dv, t):
        """Walk each ray back from t to the last standable cell, jumping by the distance to standable ground."""
        np = self.np
        t = t.copy(); idx = np.arange(len(O))
        for _ in range(4000):
            if len(idx) == 0: break
            p = O[idx] + Dv[idx] * t[idx, None]
            c = np.clip(np.floor(p[:, 0] / CELL).astype(int) + 1, 0, self.nx - 1)
            r = np.clip(np.floor(p[:, 1] / CELL).astype(int) + 1, 0, self.ny - 1)
            dd = self.dstand[r, c]
            ok = dd <= 0
            t[idx] -= np.where(ok, 0, np.maximum(dd - 1.5 * CELL, 0.5 * CELL))
            neg = t[idx] <= 0
            t[idx[neg]] = 0
            idx = idx[~(ok | neg)]
        return t

    def standable_at(self, p):
        np = self.np
        c = np.clip(np.floor(p[:, 0] / CELL).astype(int) + 1, 0, self.nx - 1)
        r = np.clip(np.floor(p[:, 1] / CELL).astype(int) + 1, 0, self.ny - 1)
        return self.stand[r, c]


def longest_line(g, step, rays=720):
    """Longest clear line between two standable points. Rays are cast from every standable grid point;
    each ray's clear length is then walked back to the last standable point on it (a ray may cross open
    air, such as a drop or an atrium, before it hits something)."""
    np = g.np
    O = g.points(g.stand, step)
    if len(O) == 0: return 0.0, None, None
    ang = np.arange(rays) * (2 * math.pi / rays)
    U = np.stack([np.cos(ang), np.sin(ang)], 1)
    L = math.hypot(g.nx, g.ny) * CELL
    best = (0.0, None, None)
    g.long_rays = 0; g.all_rays = 0
    for s0 in range(0, len(O), 150):
        o = O[s0:s0 + 150]
        OO = np.repeat(o, rays, 0); UU = np.tile(U, (len(o), 1))
        t = g.backoff(OO, UU, g.trace(OO, UU, L))
        g.long_rays += int((t >= OPEN_AT).sum()); g.all_rays += len(t)
        k = int(np.argmax(t))
        if t[k] > best[0]:
            e = OO[k] + UU[k] * t[k]
            best = (float(t[k]), tuple(round(float(v), 1) for v in OO[k]), tuple(round(float(v), 1) for v in e))
    return best


def spawn_exposure(g, step=0.5):
    np = g.np
    if g.spawn is None: return []
    inner = g.points(g.spawn, 0.25)                      # targets at full raster resolution, so no sliver is missed
    outer = g.points(g.stand & ~g.damage, step)
    out = []
    for s0 in range(0, len(outer), 200):
        o = outer[s0:s0 + 200]
        A = np.repeat(o, len(inner), 0); B = np.tile(inner, (len(o), 1))
        V = B - A; Ln = np.linalg.norm(V, axis=1); U = V / np.maximum(Ln, 1e-9)[:, None]
        t = g.trace(A, U, Ln)
        ok = t >= Ln - 1e-6
        for a, b, l in zip(A[ok], B[ok], Ln[ok]):
            out.append((round(float(l), 1), tuple(float(v) for v in a), tuple(float(v) for v in b)))
    return out


def _overlap(a, b, eps=0.05):
    ax0, ay0, ax1, ay1 = bbox(a); bx0, by0, bx1, by1 = bbox(b)
    if min(ax1, bx1) - max(ax0, bx0) <= eps or min(ay1, by1) - max(ay0, by0) <= eps: return False
    if a[0] == "c" or b[0] == "c":                     # circle against a box: nearest-point test
        c, r = (a, b) if a[0] == "c" else (b, a)
        x0, y0, x1, y1 = bbox(r)
        dx = c[1] - min(max(c[1], x0), x1); dy = c[2] - min(max(c[2], y0), y1)
        return dx * dx + dy * dy < (c[3] - eps) ** 2
    return True


def stair_lint(m):
    """Stairs need a clear run and a clear 1.5 m approach at both ends. A solid (any level) in either is
    reported; give a solid kind="none" (or the same shape as the stair) to mark it as the stair's own ramp."""
    bad = []
    for key, _ in m.states:
        sol = [it for it in m.items if it["t"] == "solid" and m.live(it, key) and it["kind"] != "none" and not it.get("over")]
        for st in (it for it in m.items if it["t"] == "stair" and m.live(it, key)):
            x0, y0, x1, y1 = bbox(st["shape"])
            if x1 - x0 >= y1 - y0: ends = [R(x0 - 1.5, y0, 1.5, y1 - y0), R(x1, y0, 1.5, y1 - y0)]
            else: ends = [R(x0, y0 - 1.5, x1 - x0, 1.5), R(x0, y1, x1 - x0, 1.5)]
            want = {"both": ends, "lo": ends[:1], "hi": ends[1:], "none": []}[st.get("ends") or "both"]
            for it in sol:
                if it["shape"] == st["shape"]: continue
                if st.get("lvls") and not any(c in it["tags"] for c in st["lvls"]): continue
                for part, box in [("run", st["shape"])] + [("end", e) for e in want]:
                    if _overlap(box, it["shape"]):
                        bad.append((key, st["text"], st["shape"][1:], part, it["shape"][1:])); break
    seen = set()
    for b in bad:
        k = b[1:]
        if k in seen: continue
        seen.add(k)
        print(f"OVER stair {b[1]} at {b[2]}: solid {b[4]} in its {b[3]} ({b[0]})")
    if not bad: print("OK   stairs: every run and both 1.5 m approaches are clear")
    return not bad


def run_check(m, only=None):
    import numpy as np
    good = True
    if not only: good &= stair_lint(m)
    for key, _ in m.states:
        print(f"== {m.name}: {key}")
        for z in m.zones:
            if z["states"] is not None and key not in z["states"]: continue
            if only and only not in z["name"]: continue
            g = _Grid(m, z, key, np)
            d, a, b = longest_line(g, z["step"])
            flag = "OK  " if d <= CAP - MARGIN else ("NEAR" if d <= CAP else "OVER")
            good &= d <= CAP - MARGIN
            print(f"{flag} {z['name']}: longest clear line {d:.1f} m  {a} -> {b}", flush=True)
            print(f"     openness: {100.0 * g.long_rays / max(g.all_rays, 1):.1f}% of sight rays from standable points run {OPEN_AT:.0f} m or more", flush=True)
            if z["spawn"]:
                exp = spawn_exposure(g)
                good &= not exp
                print(("OVER" if exp else "OK  ") + f" {z['name']}: {len(exp)} clear lines from outside the damage zone to spawn points", flush=True)
                for e in sorted(exp, reverse=True)[:5]: print("     ", e)
    return good


# ----------------------------------------------------------------------------- svg helpers
def esc(t): return t.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def text(x, y, t, size=11, weight="normal", fill="#222", anchor="middle"):
    if not t: return ""
    lines = t.split("\n"); out = []
    for i, ln in enumerate(lines):
        dy = (i - (len(lines) - 1) / 2) * (size + 2)
        out.append(f'<text x="{x:.1f}" y="{y + dy + size/3:.1f}" font-size="{size}" font-weight="{weight}" '
                   f'fill="{fill}" text-anchor="{anchor}" font-family="Helvetica,Arial,sans-serif">{esc(ln)}</text>')
    return "\n".join(out)


DEFS = ('<defs><pattern id="stairs" width="6" height="6" patternUnits="userSpaceOnUse">'
        '<path d="M0 3 H6" stroke="#555" stroke-width="1.2"/></pattern>'
        '<pattern id="water" width="10" height="10" patternUnits="userSpaceOnUse" patternTransform="rotate(30)">'
        '<path d="M0 5 H10" stroke="#1d5fa8" stroke-width="1.4" opacity="0.55"/></pattern>'
        '<pattern id="mist" width="8" height="8" patternUnits="userSpaceOnUse">'
        '<circle cx="2" cy="2" r="1.3" fill="#8aa0b0" opacity="0.6"/><circle cx="6" cy="6" r="1.3" fill="#8aa0b0" opacity="0.6"/></pattern>'
        '<pattern id="hazard" width="10" height="10" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
        '<path d="M0 5 H10" stroke="#f2b600" stroke-width="3" opacity="0.8"/></pattern>'
        '<pattern id="spawn" width="6" height="6" patternUnits="userSpaceOnUse" patternTransform="rotate(-45)">'
        '<path d="M0 3 H6" stroke="#2e7d32" stroke-width="1.2" opacity="0.7"/></pattern>'
        '<pattern id="low" width="5" height="5" patternUnits="userSpaceOnUse" patternTransform="rotate(45)">'
        '<path d="M0 2.5 H5" stroke="#333" stroke-width="1.5"/></pattern></defs>')

OVERLAY = {
    "water": 'fill="url(#water)"',
    "mist": 'fill="url(#mist)" stroke="#8aa0b0" stroke-dasharray="3 3"',
    "hazard": 'fill="url(#hazard)" stroke="#c99400" stroke-width="1.5"',
    "light": 'fill="#ffe680" fill-opacity="0.55" stroke="#d4a900" stroke-dasharray="2 2"',
    "void": 'fill="#ffffff" stroke="#999" stroke-dasharray="3 3"',
    "ice": 'fill="#dff3ff" stroke="#6aa9d8" stroke-width="1.2"',
    "track": 'fill="none" stroke="#7a5230" stroke-width="2" stroke-dasharray="1 3"',
    "core": 'fill="#e8a400" stroke="#7a5230" stroke-width="1.5"',
    "trench": 'fill="#86b9b5" fill-opacity="0.85" stroke="#4d7f7b" stroke-width="1.2"',
    "glare": 'fill="#fff3b0" fill-opacity="0.55" stroke="#e0b000" stroke-width="1.2" stroke-dasharray="6 3"',
}

SOLID = {
    "wall": 'fill="#2b2b2b"',
    "box": 'fill="#6b5440"',
    "glass": 'fill="#7fa7b8" stroke="#355" stroke-width="0.8"',
    "cloth": 'fill="#c9a0d8" stroke="#7a4b8c" stroke-width="0.8"',
    "machine": 'fill="#4a4f57"',
    "bldg": 'fill="#a59c8e" stroke="#7d7466" stroke-width="0.8"',
    "none": None,
}
