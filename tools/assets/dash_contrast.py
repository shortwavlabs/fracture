#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Mode-legend dash contrast on editor snapshots, by the V03-final QA method (criterion 3).

    python3 tools/assets/dash_contrast.py --boxes <dash_boxes.json> editor_720_2x.png [...]

The editor's pedal fills the snapshot square with the V03 front camera (CAM_FRONT_ORTHO), so the dash boxes, measured
on that camera as fractions of the frame, apply at every size. Contrast = (median panel luminance in the rows just
above and below the dash + 0.05) / (darkest pixel in the outlined dash + 0.05), relative luminance of sRGB (WCAG 2.x);
the threshold for non-text graphics is 3:1 (SC 1.4.11). Standard library only: reads 8-bit RGB/RGBA PNGs.
"""
import argparse, json, os, struct, sys, zlib


def read_png(path):
    data = open(path, "rb").read()
    assert data[:8] == b"\x89PNG\r\n\x1a\n", path
    pos, idat, w = 8, b"", 0
    while pos < len(data):
        n, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + n]
        if kind == b"IHDR":
            w, h, depth, ctype, _, _, interlace = struct.unpack(">IIBBBBB", body)
            assert depth == 8 and ctype in (2, 6) and not interlace, f"{path}: unsupported PNG"
            bpp = 3 if ctype == 2 else 4
        elif kind == b"IDAT":
            idat += body
        pos += 12 + n
    raw, stride = zlib.decompress(idat), w * bpp
    rows, prev = [], bytearray(stride)
    for y in range(h):
        f, line = raw[y * (stride + 1)], bytearray(raw[y * (stride + 1) + 1:(y + 1) * (stride + 1)])
        for i in range(stride):
            a = line[i - bpp] if i >= bpp else 0
            b, c = prev[i], prev[i - bpp] if i >= bpp else 0
            if f == 1: line[i] = (line[i] + a) & 255
            elif f == 2: line[i] = (line[i] + b) & 255
            elif f == 3: line[i] = (line[i] + (a + b) // 2) & 255
            elif f == 4:
                p = a + b - c
                pa, pb, pc = abs(p - a), abs(p - b), abs(p - c)
                line[i] = (line[i] + (a if pa <= pb and pa <= pc else b if pb <= pc else c)) & 255
        rows.append(line)
        prev = line
    return w, h, lambda x, y: tuple(rows[y][x * bpp:x * bpp + 3])


def lin(c):
    c /= 255
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def lum(p):
    return 0.2126 * lin(p[0]) + 0.7152 * lin(p[1]) + 0.0722 * lin(p[2])


def measure(path, boxes):
    W, H, px = read_png(path)
    out = {}
    for name, b in boxes.items():
        x0, y0, x1, y1 = [int(round(v * s)) for v, s in zip(b["outline"], (W, H, W, H))]
        region = [px(x, y) for x in range(x0 - 1, x1 + 1) for y in range(y0 - 1, y1 + 1)]
        g = max(2, round(H / 360))   # panel rows 2-5 px from the dash at 720 px, scaled with the image
        panel = sorted(lum(px(x, y)) for x in range(x0, x1) for y in [*range(y0 - 3 * g, y0 - g), *range(y1 + g, y1 + 3 * g)])
        out[name] = round((panel[len(panel) // 2] + 0.05) / (min(lum(p) for p in region) + 0.05), 2)
    return W, out


if __name__ == "__main__":
    ap = argparse.ArgumentParser()
    ap.add_argument("--boxes", required=True)
    ap.add_argument("images", nargs="+")
    a = ap.parse_args()
    boxes = json.load(open(a.boxes))
    worst = 99.0
    for path in a.images:
        W, r = measure(path, boxes)
        worst = min(worst, *r.values())
        print(f"{os.path.basename(path)} ({W} px): " + ", ".join(f"{k} {v:.2f}:1" for k, v in r.items()))
    print(f"lowest {worst:.2f}:1, threshold 3:1: {'pass' if worst >= 3 else 'FAIL'}")
    sys.exit(0 if worst >= 3 else 1)
