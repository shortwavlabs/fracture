#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Compare editor snapshots with the V03 front render: the editor's canvas is the render's camera frame.

    python3 tools/assets/render_compare.py <PLUGIN_FRONT_1440.png> <editor_720_2x.png>...

Each snapshot must be 1440 px (720 px at ratio 2). Prints the mean absolute error (0-255, mean of R, G, B) over the
enclosure inset 2 mm, leaving out the display window (the page draws its text there), and the mean luminance of probe
discs: the eight knob inserts (3.5 mm), the footswitch cap (4 mm) and the AUTO GAIN toggle bat (1.5 mm).
Guidance for the owner's comparison, not an acceptance criterion.
"""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from dash_contrast import read_png

K = 1440 / 140                                        # px per mm (CAM_FRONT_ORTHO, 140 mm)
P = lambda x, y: (int((x + 70) * K), int((70 - y) * K))
L = lambda c: 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2]
PROBES = {"knobs": ([(-40.4, 32), (-4, 32), (32.7, 32), (-40.4, 6.8), (-4, 6.8), (32.7, 6.8), (-37.8, -15.2),
                     (-15.9, -15.2)], 3.5), "footswitch": ([(36, -31)], 4), "toggle": ([(-25.5, -34.5)], 1.5)}


def disc(px, x, y, r):
    cx, cy = P(x, y); rr = int(r * K)
    v = [L(px(cx + i, cy + j)) for j in range(-rr, rr + 1) for i in range(-rr, rr + 1) if i * i + j * j <= rr * rr]
    return round(sum(v) / len(v))


def main():
    rw, rh, ref = read_png(sys.argv[1])
    assert rw == rh == 1440, "the reference must be the 1440 px front render"
    x0, y0 = P(-58, 54); x1, y1 = P(58, -54)             # the enclosure is +-60 x +-56 mm
    dx0, dy0 = P(-16, 52); dx1, dy1 = P(16, 43)           # the display window
    for f in sys.argv[1:]:
        w, h, px = read_png(f)
        assert w == h == 1440, f"{f}: {w} px, expected 1440"
        e = n = 0
        for y in range(y0, y1, 2):
            for x in range(x0, x1, 2):
                if not (dx0 <= x <= dx1 and dy0 <= y <= dy1):
                    a, b = px(x, y), ref(x, y); e += sum(abs(a[i] - b[i]) for i in range(3)) / 3; n += 1
        probes = {k: [disc(px, x, y, r) for x, y in pts] for k, (pts, r) in PROBES.items()}
        print(f"{os.path.basename(f)}: MAE {e / n:.2f}", probes)


if __name__ == "__main__":
    main()
