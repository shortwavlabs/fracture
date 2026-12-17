#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Where the light on the plate comes from, per term, from linear 1440 px front views (needs ffmpeg).

  split_points.py LABEL=PREFIX ...     PREFIX_full.png, PREFIX_key.png and PREFIX_nokey.png, as cycles_light_split.py
                                       and the harness (look.linear) write them
  split_points.py bands CYCLES_KEY NOSHADOW NOKEY LABEL=IMAGE ...
                                       shadow depth on cream paint in ordinary (tone-mapped) front views; the first
                                       LABEL is the reference. The key's visibility at a pixel is Cycles' key-only
                                       view over the harness's unshadowed key (NOSHADOW - NOKEY, linear, keyShadow 0
                                       and keyDirect 0 with backShadows, keyRooks and plateLight 0)

Prints, per label: the open plate (mean of two flat patches, linear), the key's share of it, each term's difference
from the first label over the pedal's face (mean and mean absolute, linear grey), and at 16 points on a
ring 14.5 mm from the centres of the DENSITY and PITCH knobs: the full light, the key's visibility (key there / key on
the open plate) and the other light's visibility (the same for everything but the key).
"""
import array, math, subprocess, sys

N, KNOBS, RING, OPEN = 1440, {"DENSITY": (304, 389), "PITCH": (678, 651)}, 150, [(166, 878), (1267, 864)]
FACE = [(i, j) for j in range(150, 1290, 3) for i in range(130, 1310, 3)]      # the pedal's face, every third pixel


def load(path):
    raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "rgb48le", "-"], capture_output=True, check=True).stdout
    a = array.array("H"); a.frombytes(raw); assert len(a) == N * N * 3, path
    return a


def lin(c):
    c /= 65535.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def at(img, x, y, r):       # mean linear grey over a (2r + 1) px square
    return sum(lin(img[(j * N + i) * 3 + c]) for j in range(y - r, y + r + 1) for i in range(x - r, x + r + 1) for c in range(3)) / (3 * (2 * r + 1) ** 2)


def points():
    for knob, (cx, cy) in KNOBS.items():
        for k in range(16):
            a = math.radians(k * 22.5)      # 0 = right, clockwise on screen
            yield f"{knob[:4]} {k * 22.5:5.1f}", round(cx + RING * math.cos(a)), round(cy + RING * math.sin(a))


def bands(key, noshadow, nokey, views):
    lut = [lin(c) for c in range(65536)]
    grey = lambda img, i, j: sum(lut[img[(j * N + i) * 3 + c]] for c in range(3)) / 3
    K, U, A = load(key), load(noshadow), load(nokey)
    pix = FACE
    names, band = ("deep (key under half visible)", "half (0.5 to 0.9)", "open (over 0.9)"), {}
    for n, (i, j) in enumerate(pix):
        u, a = grey(U, i, j), grey(A, i, j)
        if u < 0.55 or u - a < 0.2: continue       # cream paint only: stripes, print and hardware are darker
        vis = grey(K, i, j) / (u - a)
        band.setdefault(names[0 if vis < 0.5 else 1 if vis < 0.9 else 2], []).append(n)
    luma = {}
    for arg in views:
        label, path = arg.split("=", 1)
        raw = subprocess.run(["ffmpeg", "-loglevel", "error", "-i", path, "-f", "rawvideo", "-pix_fmt", "gray", "-"], capture_output=True, check=True).stdout
        assert len(raw) == N * N, path
        luma[label] = [raw[j * N + i] for i, j in pix]
    ref = next(iter(luma.values()))
    for name in names:
        idx = band[name]
        print(f"{name:30s} n={len(idx):6d}  " + "  ".join(
            f"{label} {sum(v[n] for n in idx) / len(idx):.1f} (MAE {sum(abs(v[n] - ref[n]) for n in idx) / len(idx):.1f})" for label, v in luma.items()))


if __name__ == "__main__":
    if sys.argv[1] == "bands": sys.exit(bands(*sys.argv[2:5], sys.argv[5:]))
    runs = {}
    for arg in sys.argv[1:]:
        label, prefix = arg.split("=", 1)
        img = {t: load(f"{prefix}_{t}.png") for t in ("full", "key", "nokey")}
        opened = {t: sum(at(img[t], x, y, 20) for x, y in OPEN) / len(OPEN) for t in img}
        runs[label] = (img, opened)
        print(f"{label:10s} open plate: full {opened['full']:.4f}  key {opened['key']:.4f}  nokey {opened['nokey']:.4f}  "
              f"key + nokey - full {opened['key'] + opened['nokey'] - opened['full']:+.4f}  key share {opened['key'] / opened['full']:.3f}")
    first, (ref, _) = next(iter(runs.items()))
    for label, (img, _) in list(runs.items())[1:]:
        d = {t: [at(img[t], i, j, 0) - at(ref[t], i, j, 0) for i, j in FACE] for t in img}
        print(f"{label:10s} - {first} over the face: " + "  ".join(f"{t} mean {sum(d[t]) / len(FACE):+.4f} abs {sum(map(abs, d[t])) / len(FACE):.4f}" for t in d))
    print("point       " + "".join(f"| {label:>8s}: full  keyvis  othvis " for label in runs))
    for name, x, y in points():
        row = f"{name:11s} "
        for img, opened in runs.values():
            row += "| {:14.2f}  {:6.2f}  {:6.2f} ".format(*(at(img[t], x, y, 4) / opened[t] for t in ("full", "key", "nokey")))
        print(row)
