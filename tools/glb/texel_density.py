#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Texel density of a GLB's maps against the editor's fixed camera, and what each map loses at a lower size.

  python3 -B tools/glb/texel_density.py GLB [--px-per-mm 14] [--json OUT]

Part 1, per material and node group: over triangles facing the front camera (+Y, occlusion ignored), the texels per mm
the atlas supplies (area-weighted median and 10th percentile), and the atlas size at which the median equals the
screen's pixels per mm (980 px window at ratio 2 over 140 mm = 14).
Part 2, per map: the error of a 2x and a 4x box reduction, scaled back up, against the map itself (mean and 99.9th
percentile of the largest channel difference, codes): how much each channel actually holds at its present size.
"""
import json, re, struct, subprocess, sys
import numpy as np

def main():
    path = sys.argv[1]; ppmm = float(sys.argv[sys.argv.index('--px-per-mm') + 1]) if '--px-per-mm' in sys.argv else 14.0
    f = open(path, 'rb'); f.read(12); n, _ = struct.unpack('<II', f.read(8)); g = json.loads(f.read(n)); f.read(8); blob = f.read()
    def acc(i):
        a = g['accessors'][i]; bv = g['bufferViews'][a['bufferView']]
        dt = {5126: np.float32, 5125: np.uint32, 5123: np.uint16, 5121: np.uint8}[a['componentType']]; k = {'SCALAR': 1, 'VEC2': 2, 'VEC3': 3, 'VEC4': 4}[a['type']]
        off = bv.get('byteOffset', 0) + a.get('byteOffset', 0); stride = bv.get('byteStride') or dt().itemsize * k
        raw = np.frombuffer(blob, np.uint8, count=stride * (a['count'] - 1) + dt().itemsize * k, offset=off)
        return np.lib.stride_tricks.as_strided(raw, (a['count'], dt().itemsize * k), (stride, 1)).copy().view(dt).reshape(a['count'], k).astype(np.float64)
    def local(nd):
        if 'matrix' in nd: return np.array(nd['matrix']).reshape(4, 4).T
        m = np.eye(4); x, y, z, w = nd.get('rotation', [0, 0, 0, 1])
        r = np.array([[1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)], [2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)], [2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)]])
        m[:3, :3] = r * np.array(nd.get('scale', [1, 1, 1])); m[:3, 3] = nd.get('translation', [0, 0, 0]); return m
    size = {}
    for i, im in enumerate(g['images']):
        bv = g['bufferViews'][im['bufferView']]; d = blob[bv.get('byteOffset', 0):bv.get('byteOffset', 0) + 32]
        size[i] = 1 + int.from_bytes(d[24:27], 'little') if d[12:16] == b'VP8X' else ((int.from_bytes(d[21:25], 'little') & 0x3fff) + 1 if d[12:16] == b'VP8L' else int.from_bytes(d[26:28], 'little') & 0x3fff)
    def atlas(m):
        t = m.get('normalTexture') or m.get('pbrMetallicRoughness', {}).get('baseColorTexture')
        if not t: return None
        tex = g['textures'][t['index']]; return size[tex.get('extensions', {}).get('EXT_texture_webp', {}).get('source', tex.get('source'))]
    rows = {}
    def walk(i, parent, group):
        nd = g['nodes'][i]; m = parent @ local(nd); name = nd.get('name', '')
        group = name if re.match(r'^(GG_ASSEMBLY_|GG_HW_|VIS_|LED_|DISPLAY_)', name) and group is None else group
        if 'mesh' in nd and not name.startswith('HIT_'):
            for p in g['meshes'][nd['mesh']]['primitives']:
                mat = g['materials'][p['material']]; res = atlas(mat)
                if not res or 'TEXCOORD_0' not in p['attributes']: continue
                pos = acc(p['attributes']['POSITION']); pos = (np.c_[pos, np.ones(len(pos))] @ m.T)[:, :3] * 1000; uv = acc(p['attributes']['TEXCOORD_0'])
                idx = acc(p['indices']).astype(int).reshape(-1, 3) if 'indices' in p else np.arange(len(pos)).reshape(-1, 3)
                a, b, c = pos[idx[:, 0]], pos[idx[:, 1]], pos[idx[:, 2]]; cr = np.cross(b - a, c - a); area = np.linalg.norm(cr, axis=1) / 2
                ua, ub, uc = uv[idx[:, 0]], uv[idx[:, 1]], uv[idx[:, 2]]; uarea = np.abs((ub - ua)[:, 0] * (uc - ua)[:, 1] - (ub - ua)[:, 1] * (uc - ua)[:, 0]) / 2
                ok = (area > 1e-9) & (uarea > 0); facing = ok & (cr[:, 1] / np.maximum(2 * area, 1e-12) > 0.1)
                key = (mat['name'], re.sub(r'_(Input|Output|[A-Z][a-z]+\d*|\d+)$', '', (group or name))[:34])
                r = rows.setdefault(key, {'res': res, 'd': [], 'w': [], 'all': 0.0, 'front': 0.0})
                r['d'].append(np.sqrt(uarea[facing] / area[facing]) * res); r['w'].append(area[facing]); r['all'] += area[ok].sum(); r['front'] += area[facing].sum()
        for c in nd.get('children', []): walk(c, m, group)
    for s in g['scenes'][g.get('scene', 0)]['nodes']: walk(s, np.eye(4), None)
    out = {'px_per_mm': ppmm, 'components': [], 'maps': []}
    print(f"{'material':16} {'component':34} {'atlas':>5} {'front mm2':>9} {'texel/mm med':>12} {'p10':>6} {'x screen':>8} {'size for 1:1':>12}")
    for (mat, comp), r in sorted(rows.items(), key=lambda kv: (kv[0][0], -kv[1]['front'])):
        if r['front'] < 1: continue
        d = np.concatenate(r['d']); w = np.concatenate(r['w']); o = np.argsort(d); cw = np.cumsum(w[o]) / w.sum()
        med, p10 = d[o][np.searchsorted(cw, 0.5)], d[o][np.searchsorted(cw, 0.1)]
        print(f"{mat[4:]:16} {comp:34} {r['res']:5d} {r['front']:9.0f} {med:12.1f} {p10:6.1f} {med / ppmm:8.2f} {r['res'] * ppmm / med:12.0f}")
        out['components'].append({'material': mat, 'component': comp, 'atlas': r['res'], 'front_mm2': round(r['front']), 'texel_per_mm_median': round(med, 1), 'p10': round(p10, 1)})
    print(f"\n{'map':22} {'size':>5}  2x: mean  p99.9   4x: mean  p99.9")
    for i, im in enumerate(g['images']):
        bv = g['bufferViews'][im['bufferView']]; d = blob[bv.get('byteOffset', 0):bv.get('byteOffset', 0) + bv['byteLength']]
        a = np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-f', 'webp_pipe', '-i', '-', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'], input=d, capture_output=True).stdout, np.uint8).reshape(size[i], size[i], 3).astype(np.float32)
        e = []
        for k in (2, 4):
            lo = a.reshape(size[i] // k, k, size[i] // k, k, 3).mean(axis=(1, 3)); diff = np.abs(a - np.repeat(np.repeat(lo, k, 0), k, 1)).max(axis=2)
            e += [float(diff.mean()), float(np.percentile(diff[::3, ::3], 99.9))]
        print(f"{im['name']:22} {size[i]:5d}  {e[0]:8.2f} {e[1]:6.0f}   {e[2]:8.2f} {e[3]:6.0f}")
        out['maps'].append({'map': im['name'], 'size': size[i], 'err2_mean': round(e[0], 2), 'err2_p999': round(e[1]), 'err4_mean': round(e[2], 2), 'err4_p999': round(e[3])})
    if '--json' in sys.argv: json.dump(out, open(sys.argv[sys.argv.index('--json') + 1], 'w'), indent=1)

if __name__ == '__main__':
    main()
