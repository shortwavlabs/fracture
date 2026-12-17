# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Phase C: is an optimized GLB still the same interactive asset, and do its captures match the reference's?
  validate_candidate.py contract REF.glb CAND.glb      node tree, names, transforms, extras, materials, textures' roles: all unchanged
  validate_candidate.py pairs FOLDER REFPREFIX CANDPREFIX   every <REFPREFIX>_x.png against <CANDPREFIX>_x.png (harness/validate.js)
Exit 1 on a contract difference. The pairs are measurements, not a verdict: the images are judged by eye (the record's section 14)."""
import json, struct, subprocess, sys, glob, os
import numpy as np

def gltf(path):
    with open(path, 'rb') as f:
        f.seek(12); n = struct.unpack('<I', f.read(4))[0]; f.seek(20); return json.loads(f.read(n))

def contract(a, b):
    A, B, bad = gltf(a), gltf(b), []
    if len(A['nodes']) != len(B['nodes']): bad.append(f"node count {len(A['nodes'])} != {len(B['nodes'])}")
    for i, (x, y) in enumerate(zip(A['nodes'], B['nodes'])):
        for k in sorted(set(x) | set(y)):
            if k != 'mesh' and x.get(k) != y.get(k): bad.append(f"node {x.get('name')}: {k} differs")
        if ('mesh' in x) != ('mesh' in y): bad.append(f"node {x.get('name')}: mesh presence differs"); continue
        if 'mesh' in x:
            p, q = A['meshes'][x['mesh']]['primitives'], B['meshes'][y['mesh']]['primitives']
            if [r.get('material') for r in p] != [r.get('material') for r in q]: bad.append(f"node {x['name']}: materials differ")
            for r, s in zip(p, q):
                lo, hi = A['accessors'][r['attributes']['POSITION']], B['accessors'][s['attributes']['POSITION']]
                grow = max(max(abs(u - v) for u, v in zip(lo[m], hi[m])) for m in ('min', 'max'))
                if grow > 2.5e-4: bad.append(f"node {x['name']}: bounding box moved {grow * 1000:.3f} mm")      # the relief's own depth is 0.18 mm
    if A['materials'] != B['materials']: bad.append('materials differ')      # as values: 1.0 and 1 are the same number
    if A.get('scenes') != B.get('scenes') or A.get('scene') != B.get('scene'): bad.append('scenes differ')
    if [i['name'] for i in A['images']] != [i['name'] for i in B['images']]: bad.append('image names differ')
    if [t.get('source', t.get('extensions', {}).get('EXT_texture_webp', {}).get('source')) for t in A['textures']] != [t.get('source', t.get('extensions', {}).get('EXT_texture_webp', {}).get('source')) for t in B['textures']]: bad.append('texture sources differ')
    sem = [n['name'] for n in A['nodes'] if n.get('name', '').startswith(('CTRL_', 'SWITCH_', 'BTN_', 'LED_', 'HIT_', 'DISPLAY_'))]
    print(f"{len(A['nodes'])} nodes, {len(sem)} semantic nodes, {len(A['materials'])} materials, {len(A['images'])} images compared")
    for line in bad: print('DIFFERENT:', line)
    print('contract:', 'FAILED' if bad else 'unchanged'); return 1 if bad else 0

def load(p):
    w, h = map(int, subprocess.check_output(['ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_entries', 'stream=width,height', '-of', 'csv=p=0', p]).decode().strip().split(','))
    return np.frombuffer(subprocess.check_output(['ffmpeg', '-v', 'error', '-i', p, '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-']), np.uint8).reshape(h, w, 3).astype(int)

def pairs(folder, r, c):
    print(f"{'state':34} {'size':>10}  over 8/255   over 40/255   max   mean")
    for ref in sorted(glob.glob(os.path.join(folder, f'{r}_*.png'))):
        name = os.path.basename(ref)[len(r) + 1:-4]; cand = os.path.join(folder, f'{c}_{name}.png')
        if not os.path.exists(cand): print(f'{name:34} no candidate capture'); continue
        a, b = load(ref), load(cand)
        if a.shape != b.shape: print(f'{name:34} sizes differ {a.shape} {b.shape}'); continue
        d = np.abs(a - b).max(2)
        print(f"{name:34} {a.shape[1]:>5}x{a.shape[0]:<5} {100 * (d > 8).mean():8.3f} %  {100 * (d > 40).mean():9.3f} %  {d.max():4d}  {d.mean():.3f}")
    return 0

if __name__ == '__main__':
    sys.exit(contract(*sys.argv[2:4]) if sys.argv[1] == 'contract' else pairs(*sys.argv[2:5]))
