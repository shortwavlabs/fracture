#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""A picture for the manual review of a class B comparison: around the largest differing patches of one view, the
oracle, the candidate and their difference x8, side by side, magnified.

  python3 -B tools/glb/oracle_review.py ORACLE.png CANDIDATE.png OUT.png [--patches 4] [--box 96] [--zoom 4]
"""
import argparse, subprocess
import numpy as np
from scipy import ndimage
from validate_candidate import load

def main():
    a = argparse.ArgumentParser(); a.add_argument('oracle'); a.add_argument('candidate'); a.add_argument('out')
    a.add_argument('--patches', type=int, default=4); a.add_argument('--box', type=int, default=96); a.add_argument('--zoom', type=int, default=4)
    o = a.parse_args(); A, B = load(o.oracle)[..., :3], load(o.candidate)[..., :3]
    d = np.abs(A - B); lab, n = ndimage.label(d.max(axis=2) > 8)
    if not n: print('no difference over 8 codes'); return
    sizes = np.bincount(lab.ravel())[1:]; rows = []
    for i in np.argsort(-sizes)[:o.patches]:
        cy, cx = map(int, ndimage.center_of_mass(lab == i + 1)); h = o.box // 2
        y0 = min(max(cy - h, 0), A.shape[0] - o.box); x0 = min(max(cx - h, 0), A.shape[1] - o.box); s = np.s_[y0:y0 + o.box, x0:x0 + o.box]
        rows.append(np.concatenate([A[s], B[s], np.clip(d[s] * 8, 0, 255)], axis=1)); print(f'patch of {sizes[i]} px at x {cx}, y {cy}; max {d[s].max():.0f}')
    img = np.concatenate(rows, axis=0).astype(np.uint8).repeat(o.zoom, axis=0).repeat(o.zoom, axis=1)
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-s', f'{img.shape[1]}x{img.shape[0]}', '-i', '-', o.out], input=img.tobytes(), check=True)

if __name__ == '__main__':
    main()
