#!/usr/bin/env python3
"""Throughput vs capacity plot from scripts/bench.sh CSV output. No dependencies.

Usage: scripts/plot_throughput.py <csv prefix> <out.svg>
  csv prefix  e.g. results/csv/20261213-120000_final-presentation  (reads <prefix>_run*.csv)

Per variant and capacity: the line is the median of the per-run medians, the shaded band is
the min-max range across runs (thread placement varies between runs on macOS).
"""
import csv
import glob
import re
import statistics
import sys

prefix, out = sys.argv[1], sys.argv[2]

# Fixed series order = fixed color order (color follows the variant, never its rank).
SERIES = [
    ("BaselineQueue", "baseline (no padding, seq_cst)", "#257de0"),
    ("PaddedQueue", "padded 128", "#f47230"),
    ("Padded_64_Queue", "padded 64 (overlaps padded 128)", "#00b894"),
    ("Padded_Order_Queue", "padded 128 + acq/rel", "#f2a600"),
    ("CachedQueue", "cached indices 128 + acq/rel", "#ee7fac"),
]

data = {}  # (queue, capacity) -> [median M items/s per run]
runs = sorted(glob.glob(f"{prefix}_run*.csv"))
for path in runs:
    with open(path) as f:
        lines = f.read().splitlines()
    start = next(i for i, l in enumerate(lines) if l.startswith("name,"))
    for row in csv.DictReader(lines[start:]):
        m = re.match(r"BM_Throughput<(\w+)<int>>/(\d+)/real_time_median", row["name"])
        if m:
            data.setdefault((m[1], int(m[2])), []).append(float(row["items_per_second"]) / 1e6)

caps = sorted({c for _, c in data})
W, H = 720, 440
L, R, T, B = 64, 24, 104, 56
ymax = max(max(v) for v in data.values())
step = 50 if ymax > 150 else 20
ytop = (int(ymax // step) + 1) * step
x = lambda i: L + (W - L - R) * (i + 0.5) / len(caps)
y = lambda v: T + (H - T - B) * (1 - v / ytop)

svg = [f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 {W} {H}" width="{W}" height="{H}" '
       f'font-family="-apple-system, Helvetica, Arial, sans-serif">',
       f'<rect width="{W}" height="{H}" fill="#ffffff"/>',
       f'<text x="{L}" y="24" font-size="16" font-weight="600" fill="#191919">'
       f'SPSC throughput vs capacity (2 threads, int payload)</text>',
       f'<text x="{L}" y="42" font-size="11.5" fill="#666666">Line: median of {len(runs)} process runs '
       f'(each = median of 10 reps, random interleaving). Band: min–max across runs.</text>',
       f'<text x="{L}" y="57" font-size="11.5" fill="#666666">Apple M4 Pro, macOS 15, AppleClang 17 -O3, '
       f'no thread pinning.</text>']
for v in range(0, ytop + 1, step):
    svg.append(f'<line x1="{L}" x2="{W - R}" y1="{y(v):.1f}" y2="{y(v):.1f}" stroke="#e6e6e6" stroke-width="1"/>')
    svg.append(f'<text x="{L - 8}" y="{y(v) + 4:.1f}" font-size="11" fill="#666666" text-anchor="end">{v}</text>')
svg.append(f'<text transform="translate(16,{(T + H - B) / 2}) rotate(-90)" font-size="11.5" fill="#666666" '
           f'text-anchor="middle">M items / s</text>')
for i, c in enumerate(caps):
    svg.append(f'<text x="{x(i):.1f}" y="{H - B + 18}" font-size="11" fill="#666666" text-anchor="middle">{c}</text>')
svg.append(f'<text x="{(L + W - R) / 2}" y="{H - 14}" font-size="11.5" fill="#666666" text-anchor="middle">'
           f'capacity (elements)</text>')

# Legend in one row above the plot.
lx, ly = L, 72
for q, label, color in SERIES:
    if not any(k[0] == q for k in data):
        continue
    w = 14 + 5.9 * len(label) + 18
    if lx + w > W - R:
        lx, ly = L, ly + 18
    svg.append(f'<rect x="{lx}" y="{ly}" width="10" height="10" rx="2" fill="{color}"/>')
    svg.append(f'<text x="{lx + 14}" y="{ly + 9}" font-size="11" fill="#191919">{label}</text>')
    lx += w

for q, label, color in SERIES:
    pts = [(i, data[(q, c)]) for i, c in enumerate(caps) if (q, c) in data]
    if not pts:
        continue
    band = [(x(i), y(max(v))) for i, v in pts] + [(x(i), y(min(v))) for i, v in reversed(pts)]
    svg.append(f'<polygon points="{" ".join(f"{a:.1f},{b:.1f}" for a, b in band)}" fill="{color}" opacity="0.18"/>')
    line = " ".join(f"{x(i):.1f},{y(statistics.median(v)):.1f}" for i, v in pts)
    svg.append(f'<polyline points="{line}" fill="none" stroke="{color}" stroke-width="2"/>')
    for i, v in pts:
        med = statistics.median(v)
        svg.append(f'<circle cx="{x(i):.1f}" cy="{y(med):.1f}" r="4" fill="{color}" stroke="#ffffff" stroke-width="2">'
                   f'<title>{label}, capacity {caps[i]}: median {med:.1f} M/s, range {min(v):.1f}–{max(v):.1f}</title></circle>')
svg.append('</svg>')

with open(out, "w") as f:
    f.write("\n".join(svg))

# Table view (same numbers as the plot) on stdout.
print(f"{'variant':32}" + "".join(f"{c:>18}" for c in caps))
for q, label, _ in SERIES:
    cells = []
    for c in caps:
        v = data.get((q, c))
        cells.append(f"{statistics.median(v):6.1f} ({min(v):.0f}–{max(v):.0f})" if v else "")
    print(f"{label:32}" + "".join(f"{s:>18}" for s in cells))
