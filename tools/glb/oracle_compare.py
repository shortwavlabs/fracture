#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Compare a harness capture with the frozen WKWebView oracle (the private P3 GLB recovery record section 17).

  python3 -B tools/glb/oracle_compare.py ORACLE CANDIDATE [--json OUT]

ORACLE and CANDIDATE hold the same state folders (default, moved), each written by
  fracture_editor_harness --shots DIR --settle 4000 --tiles [--set ...]
Class A (a change that must not move a pixel): every file byte-identical.
Class B (a change that may), per production view (editor_*, canvas_*): at most 0.1 % of pixels more than 8 codes from
the oracle, no connected patch of such pixels larger than 16 px, 99.9th percentile of the difference at most 8 codes;
then the views are looked at. The 3x tiles (tile_*) are macro views: reported, not a rule. Exit 0 if class B holds.
"""
import glob, json, os, sys
import numpy as np
from scipy import ndimage
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from validate_candidate import load

def stats(a, b):
    d = np.abs(a - b).max(axis=2)
    over = d > 8
    patch = int(np.bincount(ndimage.label(over)[0].ravel())[1:].max()) if over.any() else 0
    return {'over8_pct': round(100 * over.mean(), 4), 'patch_px': patch, 'p999': int(np.percentile(d, 99.9)), 'max': int(d.max())}

def main():
    oracle, cand = sys.argv[1], sys.argv[2]
    out, identical, worst, fails = {}, 0, {}, []
    for ref in sorted(glob.glob(os.path.join(oracle, '*', '*.png'))):
        key = os.path.relpath(ref, oracle); c = os.path.join(cand, key)
        if not os.path.exists(c): continue
        if open(ref, 'rb').read() == open(c, 'rb').read(): identical += 1; out[key] = 'identical'; continue
        s = out[key] = stats(load(ref), load(c))
        macro = os.path.basename(key).startswith('tile_')
        ok = s['over8_pct'] <= 0.1 and s['patch_px'] <= 16 and s['p999'] <= 8
        if not ok and not macro: fails.append(key)
        print(f"{key:28} {'macro' if macro else 'view '} over8 {s['over8_pct']:7.4f} %  patch {s['patch_px']:6d} px  p99.9 {s['p999']:3d}  max {s['max']:3d}  {'' if ok else 'OVER'}")
    n = len(out)
    print(f"{identical} of {n} identical; class {'A' if identical == n else 'B'}: {'pass' if not fails else 'FAIL ' + ', '.join(fails)}")
    if '--json' in sys.argv: json.dump(out, open(sys.argv[sys.argv.index('--json') + 1], 'w'), indent=1)
    return 1 if fails or not n else 0

if __name__ == '__main__':
    sys.exit(main())
