#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Write a copy of a GLB with some of its WebP maps reduced by whole powers of two (Phase D.1 texture experiments).

  python3 -B tools/glb/resize_maps.py IN.glb OUT.glb NAME_REGEX=SIZE [NAME_REGEX=SIZE ...]

Each map whose name matches is reduced to SIZE px by an exact box filter (base colour in linear light, as the GPU builds
its own mipmaps), and stored as PNG (this machine's ffmpeg has no WebP encoder): the reduced map is then the mip level the renderer already sampled
wherever the screen showed fewer pixels than texels. Everything else in the file is copied byte for byte.
Prints each change; exits 1 if a pattern matches nothing or a size is not a power-of-two reduction.
"""
import json, re, struct, subprocess, sys
import numpy as np

def to_linear(c): return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)
def to_srgb(c): return np.where(c <= 0.0031308, c * 12.92, 1.055 * np.maximum(c, 0) ** (1 / 2.4) - 0.055)

def main():
    src, dst, rules = sys.argv[1], sys.argv[2], [(re.compile(a.rsplit('=', 1)[0]), int(a.rsplit('=', 1)[1])) for a in sys.argv[3:]]
    f = open(src, 'rb'); head = f.read(12); n, _ = struct.unpack('<II', f.read(8)); g = json.loads(f.read(n)); f.read(8); blob = f.read()
    assert len(g['buffers']) == 1
    new, used = {}, set()
    for im in g['images']:
        rule = next(((r, s) for r, s in rules if r.search(im['name'])), None)
        if not rule: continue
        used.add(rule[0].pattern)
        bv = g['bufferViews'][im['bufferView']]; data = blob[bv.get('byteOffset', 0):bv.get('byteOffset', 0) + bv['byteLength']]
        w, h = map(int, subprocess.check_output(['ffprobe', '-v', 'error', '-f', 'webp_pipe', '-i', '-', '-select_streams', 'v:0', '-show_entries', 'stream=width,height', '-of', 'csv=p=0'], input=data).decode().strip().split(','))
        k = w // rule[1]
        if w != h or k < 1 or k & (k - 1) or rule[1] * k != w: sys.exit(f"{im['name']}: {w} px cannot be box-reduced to {rule[1]}")
        if k == 1: continue
        a = np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-f', 'webp_pipe', '-i', '-', '-f', 'rawvideo', '-pix_fmt', 'rgba', '-'], input=data, capture_output=True, check=True).stdout, np.uint8).reshape(h, w, 4).astype(np.float64) / 255
        srgb = im['name'].endswith('base_color')
        if srgb: a[..., :3] = to_linear(a[..., :3])
        a = a.reshape(h // k, k, w // k, k, 4).mean(axis=(1, 3))
        if srgb: a[..., :3] = to_srgb(a[..., :3])
        out = np.clip(np.rint(a * 255), 0, 255).astype(np.uint8)
        opaque = bool((out[..., 3] == 255).all())
        enc = subprocess.run(['ffmpeg', '-v', 'error', '-f', 'rawvideo', '-pix_fmt', 'rgba', '-s', f'{w // k}x{h // k}', '-i', '-', '-c:v', 'png', '-compression_level', '9',
                              '-pix_fmt', 'rgb24' if opaque else 'rgba', '-f', 'image2pipe', '-'], input=out.tobytes(), capture_output=True, check=True).stdout
        back = np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-f', 'png_pipe', '-i', '-', '-f', 'rawvideo', '-pix_fmt', 'rgba', '-'], input=enc, capture_output=True, check=True).stdout, np.uint8).reshape(h // k, w // k, 4)
        assert (back == out).all(), f"{im['name']}: the stored map is not what was computed"
        index = g['images'].index(im); im['mimeType'] = 'image/png'
        for t in g['textures']:      # the reduced map is a PNG: its textures name it as glTF's own source
            if t.get('extensions', {}).get('EXT_texture_webp', {}).get('source') == index:
                t['source'] = index; del t['extensions']['EXT_texture_webp']
                if not t['extensions']: del t['extensions']
        new[im['bufferView']] = enc
        print(f"{im['name']:22} {w} -> {w // k} px, {len(data) / 1e6:.2f} -> {len(enc) / 1e6:.2f} MB")
    missing = [r.pattern for r, _ in rules if r.pattern not in used]
    if missing: sys.exit('no map matches: ' + ', '.join(missing))
    parts, off = [], 0
    for i, bv in enumerate(g['bufferViews']):
        d = new.get(i, blob[bv.get('byteOffset', 0):bv.get('byteOffset', 0) + bv['byteLength']])
        bv['byteOffset'], bv['byteLength'] = off, len(d); d += b'\0' * (-len(d) % 4); parts.append(d); off += len(d)
    bin_ = b''.join(parts); g['buffers'][0]['byteLength'] = len(bin_)
    js = json.dumps(g, separators=(',', ':')).encode(); js += b' ' * (-len(js) % 4)
    open(dst, 'wb').write(b'glTF' + struct.pack('<II', 2, 12 + 8 + len(js) + 8 + len(bin_)) + struct.pack('<I4s', len(js), b'JSON') + js + struct.pack('<I4s', len(bin_), b'BIN\0') + bin_)
    print(f'{dst}: {(28 + len(js) + len(bin_)) / 1e6:.1f} MB')

if __name__ == '__main__':
    main()
