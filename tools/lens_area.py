#!/usr/bin/env python3
"""lens_area.py FOLDER left,right,down,up (the left eye's tangents, as the viewer prints them): what of the eyes' pictures a headset's
panels show, for one whose runtime does not say (XR_KHR_visibility_mask). FOLDER: 0.png to 27.png, the headset's own screenshots of the viewer's
patterns (`--orders`, "chart 0" to "chart 27"). Prints a map, and how far it goes each way for render/lenses.cpp. Needs ffmpeg."""
import math, subprocess, sys

SIDE, W, H, WAYS = 128, 2064, 1104, 128
folder, (left, right, down, up) = sys.argv[1], map(float, sys.argv[2].split(","))
from concurrent.futures import ThreadPoolExecutor
def look(k):
    return subprocess.run(["ffmpeg", "-loglevel", "error", "-i", f"{folder}/{k}.png", "-vf", f"scale={W}:{H}:flags=area", "-pix_fmt", "gray", "-f", "rawvideo", "-"], capture_output=True, check=True).stdout
with ThreadPoolExecutor(8) as pool:
    p = list(pool.map(look, range(28)))
seen = [{}, {}]
for i in range(W * H):
    n = [0, 0]
    for axis in (0, 1):
        for b in range(7):
            d = p[axis * 7 + b][i] - p[axis * 7 + b + 14][i]
            if abs(d) < 24: break
            n[axis] |= (d > 0) << b
        else: continue
        break
    else:
        for axis in (0, 1):
            g = n[axis]
            for s in (4, 2, 1): g ^= g >> s
            n[axis] = g
        e = int(i % W >= W // 2)
        seen[e][tuple(n)] = seen[e].get(tuple(n), 0) + 1
edges = [(left, right), (-right, -left)]
for e in (0, 1):
    lo, hi = edges[e]
    # A field counts with enough of the panel's pixels that agree on it (a menu over the patterns gives a few stray ones), and next to others.
    cells = {c for c, k in seen[e].items() if k >= 12}
    cells = {(x, y) for x, y in cells if sum((x + a, y + b) in cells for a in (-1, 0, 1) for b in (-1, 0, 1)) >= 5}
    # (A menu may cover the middle: what lies between shown ones in its row and in its column is shown.)
    rows, columns = {}, {}
    for x, y in cells: rows.setdefault(y, []).append(x), columns.setdefault(x, []).append(y)
    inside = cells | {(x, y) for y in rows for x in columns if min(rows[y]) <= x <= max(rows[y]) and min(columns[x]) <= y <= max(columns[x])}
    print(f"eye {e}: {len(inside) / SIDE ** 2:.1%} shown; columns {min(columns)} to {max(columns)}, rows {min(rows)} to {max(rows)} of {SIDE}")
    if e == 0 or "-v" in sys.argv:
        for y in range(0, SIDE, 4): print("".join("#" if (x, y) in cells else "+" if (x, y) in inside else "." for x in range(0, SIDE, 2)))
    at = lambda x, y: (lo + (hi - lo) * x / SIDE, up - (up - down) * y / SIDE)
    # (Both eyes' together, the right one turned over: the outline is the same but for a field here and there.)
    every = (every if e else set()) | {(x if e == 0 else -x, y) for x, y in (at(x + a, y + b) for x, y in inside for a in (0, 1) for b in (0, 1))}
middle = [(min(c[k] for c in every) + max(c[k] for c in every)) / 2 for k in (0, 1)]
reach = [0.0] * WAYS # the farthest between this way and the next
for x, y in every:
    k = int(math.atan2(y - middle[1], x - middle[0]) / (2 * math.pi) % 1 * WAYS) % WAYS
    reach[k] = max(reach[k], math.hypot(x - middle[0], y - middle[1]))
print("the left eye's: middle {%.4ff, %.4ff}, reach {%s}" % (*middle, ", ".join("%.3ff" % max(reach[k], reach[k - 1]) for k in range(WAYS))))
