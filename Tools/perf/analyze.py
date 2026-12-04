#!/usr/bin/env python3
"""Summarise a bench.py run directory: per-segment frame times, thread split, GPU passes.

  analyze.py RUN_DIR [--passes] [--json]
1% low = the mean of the slowest 1% of frames (reported as a frame time and as fps); p99 is the 99th
percentile frame time. The first 3 frames of each capture are dropped (CsvProfile start hitch).
"""
import csv, glob, json, os, statistics as st, sys

csv.field_size_limit(10**9)


def load(path):
    rows = list(csv.reader(open(path, errors="replace")))
    meta = rows[-1]
    hdr = rows[-2] if meta and meta[0].startswith("[") else rows[0]
    body = rows[1:-2] if meta and meta[0].startswith("[") else rows[1:]
    cols = {n: [] for n in hdr}
    for r in body[3:]:
        for i, n in enumerate(hdr):
            v = r[i] if i < len(r) else ""
            try:
                cols[n].append(float(v))
            except ValueError:
                cols[n].append(0.0)
    md = {meta[i].strip("[]"): meta[i + 1] for i in range(0, len(meta) - 1, 2)} if meta and meta[0].startswith("[") else {}
    return cols, md


def summarise(cols):
    ft = sorted(cols["FrameTime"])
    n = len(ft)
    k = max(1, n // 100)
    worst = ft[-k:]
    s = dict(frames=n, avg=st.mean(ft), fps=1000 / st.mean(ft), p99=ft[min(n - 1, int(n * 0.99))], low1=st.mean(worst),
             low1fps=1000 / st.mean(worst), median=ft[n // 2], max=ft[-1])
    for k2 in ("GameThreadTime", "RenderThreadTime", "GPUTime", "RHIThreadTime", "RHI/DrawCalls", "RHI/PrimitivesDrawn",
               "GPUSceneInstanceCount", "RenderThreadIdle/Total", "Exclusive/GameThread/EventWait"):
        if k2 in cols:
            s[k2] = st.mean(cols[k2])
    s["gpu"] = {k2[4:]: st.mean(v) for k2, v in cols.items() if k2.startswith("GPU/")}
    s["draws"] = {k2[9:]: st.mean(v) for k2, v in cols.items() if k2.startswith("DrawCall/")}
    s["gt"] = {k2.split("/", 2)[2]: st.mean(v) for k2, v in cols.items() if k2.startswith("Exclusive/GameThread/")}
    s["rt"] = {k2.split("/", 2)[2]: st.mean(v) for k2, v in cols.items() if k2.startswith("Exclusive/RenderThread/")}
    return s


def run(d):
    meta = json.load(open(os.path.join(d, "meta.json")))
    files = sorted(glob.glob(os.path.join(d, "csv", "*.csv")))
    segs = meta["segs"]
    if len(files) != len(segs):
        print(f"WARNING {d}: {len(files)} CSVs for {len(segs)} segments", file=sys.stderr)
    out = []
    for name, f in zip(segs, files):
        try:
            cols, md = load(f)
            if len(cols.get("FrameTime", [])) < 30:
                raise IndexError
        except IndexError:
            print(f"skipping truncated capture {name}", file=sys.stderr); continue
        s = summarise(cols)
        s["name"] = name
        out.append(s)
    return meta, out


if __name__ == "__main__":
    d = sys.argv[1]
    meta, segs = run(d)
    if "--json" in sys.argv:
        json.dump(segs, sys.stdout); sys.exit()
    print(f"# {os.path.basename(d.rstrip('/'))}  host={meta['host']} res={meta['res']}")
    print(f"{'segment':22} {'frames':>6} {'avg ms':>7} {'fps':>6} {'p99 ms':>7} {'1%low ms':>8} {'1%low fps':>9} {'GT':>6} {'RT':>6} {'GPU':>6} {'RHI':>5} {'draws':>6}")
    for s in segs:
        print(f"{s['name']:22} {s['frames']:6d} {s['avg']:7.2f} {s['fps']:6.1f} {s['p99']:7.2f} {s['low1']:8.2f} {s['low1fps']:9.1f} "
              f"{s.get('GameThreadTime', 0):6.2f} {s.get('RenderThreadTime', 0):6.2f} {s.get('GPUTime', 0):6.2f} {s.get('RHIThreadTime', 0):5.2f} {s.get('RHI/DrawCalls', 0):6.0f}")
    if "--passes" in sys.argv:
        for s in segs:
            print(f"\n## {s['name']}: GPU passes (ms, mean; CSV GPU stats)  sum={sum(s['gpu'].values()):.2f}  GPUTime={s.get('GPUTime', 0):.2f}")
            for k, v in sorted(s["gpu"].items(), key=lambda kv: -kv[1]):
                if v >= 0.05:
                    print(f"  {k:32} {v:6.2f}")
            print("  game thread: " + ", ".join(f"{k} {v:.2f}" for k, v in sorted(s["gt"].items(), key=lambda kv: -kv[1])[:8]))
            print("  render thread: " + ", ".join(f"{k} {v:.2f}" for k, v in sorted(s["rt"].items(), key=lambda kv: -kv[1])[:10]))
            print("  draw calls: " + ", ".join(f"{k} {v:.0f}" for k, v in sorted(s["draws"].items(), key=lambda kv: -kv[1])[:8] if v >= 1))
