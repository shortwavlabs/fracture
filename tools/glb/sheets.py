#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Side-by-side sheets for the visual gate: approved Cycles render (left) | Three.js capture (right). Needs ffmpeg.

  sheets.py pair REF.png RT.png OUT.png [--size 1000] [--crop X,Y,W,H]   crop is in fractions of the frame (0..1)
  sheets.py row OUT.png A.png B.png ...  [--size 480]                    captures in one row (LED states, editor sizes)
"""
import argparse, subprocess, sys

ap = argparse.ArgumentParser()
ap.add_argument("kind", choices=("pair", "row"))
ap.add_argument("files", nargs="+")
ap.add_argument("--size", type=int)
ap.add_argument("--crop")
a = ap.parse_args()

crop = ""
if a.crop:
    x, y, w, h = (float(v) for v in a.crop.split(","))
    crop = f"crop=iw*{w}:ih*{h}:iw*{x}:ih*{y},"
if a.kind == "pair":
    ref, rt, out = a.files
    ins, size = [ref, rt], a.size or 1000
else:
    out, *ins = a.files
    size = a.size or 480
chains = "".join(f"[{i}]{crop}scale=-2:{size}:flags=lanczos,pad=iw+8:ih:4:0:white[v{i}];" for i in range(len(ins)))
graph = chains + "".join(f"[v{i}]" for i in range(len(ins))) + f"hstack={len(ins)}"
cmd = ["ffmpeg", "-y", "-loglevel", "error"] + [x for f in ins for x in ("-i", f)] + ["-filter_complex", graph, "-frames:v", "1", out]
sys.exit(subprocess.run(cmd).returncode)
