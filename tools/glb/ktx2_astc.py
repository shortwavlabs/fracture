#!/usr/bin/env python3
"""PROTOTYPE (Phase D.1, not adopted): a copy of a GLB with its maps as KTX2 files holding plain ASTC 4x4 blocks.

  python3 -B tools/glb/ktx2_astc.py IN.glb OUT.glb [NAME_REGEX]

No Basis Universal, no supercompression: three.js's KTX2Loader hands such a file to the GPU as it is (createRawTexture),
with no transcoder, worker or WebAssembly. Each map (all, or those whose name matches) gets a full mip chain built by
exact box reduction (base colour in linear light), each level encoded by macOS's own ImageIO encoder (`sips -s format
astc`: no tool installed; its quality setting is not exposed). The textures name the map through KHR_texture_basisu,
the only hook GLTFLoader has for KTX2 (strictly, that extension is for Basis payloads: a prototype's shortcut).
"""
import json, os, re, struct, subprocess, sys, tempfile
import numpy as np
from resize_maps import to_linear, to_srgb

def astc(rgba, tmp):
    h, w = rgba.shape[:2]; png, out = os.path.join(tmp, 'l.png'), os.path.join(tmp, 'l.astc')
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-f', 'rawvideo', '-pix_fmt', 'rgba', '-s', f'{w}x{h}', '-i', '-', '-pix_fmt', 'rgba', png], input=rgba[::-1].tobytes(), check=True)   # sips writes the rows bottom-up (seen in the editor: the first prototype's maps were upside down)
    subprocess.run(['sips', '-s', 'format', 'astc', png, '--out', out], check=True, capture_output=True)
    d = open(out, 'rb').read()
    assert d[:4] == b'\x13\xab\xa1\x5c' and d[4:7] == b'\x04\x04\x01', 'not an ASTC 4x4 file'
    assert int.from_bytes(d[7:10], 'little') == w and int.from_bytes(d[10:13], 'little') == h and len(d) - 16 == -(-w // 4) * -(-h // 4) * 16
    return d[16:]

def ktx2(levels, w, h, srgb):
    n = len(levels)
    dfd = struct.pack('<IHHBBBB4B8BHBB4BII', 0, 2, 40, 162, 1, 2 if srgb else 1, 0, 3, 3, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 127, 0, 0, 0, 0, 0, 0, 0xFFFFFFFF)
    dfd = struct.pack('<I', 4 + len(dfd)) + dfd
    head = 12 + 36 + 32 + 24 * n; off = head + len(dfd); off += -off % 16
    index, body = [None] * n, b''
    for i in range(n - 1, -1, -1):      # the file holds the smallest level first
        index[i] = struct.pack('<QQQ', off + len(body), len(levels[i]), len(levels[i])); body += levels[i]; body += b'\0' * (-len(body) % 16)
    out = b'\xabKTX 20\xbb\r\n\x1a\n' + struct.pack('<9I', 158 if srgb else 157, 1, w, h, 0, 0, 1, n, 0) + struct.pack('<IIIIQQ', head, len(dfd), 0, 0, 0, 0) + b''.join(index) + dfd
    return out + b'\0' * (off - len(out)) + body

def main():
    src, dst = sys.argv[1], sys.argv[2]; only = re.compile(sys.argv[3]) if len(sys.argv) > 3 else None
    f = open(src, 'rb'); f.read(12); n, _ = struct.unpack('<II', f.read(8)); g = json.loads(f.read(n)); f.read(8); blob = f.read()
    new, gpu = {}, 0
    with tempfile.TemporaryDirectory() as tmp:
        for index, im in enumerate(g['images']):
            if only and not only.search(im['name']): continue
            bv = g['bufferViews'][im['bufferView']]; data = blob[bv.get('byteOffset', 0):bv.get('byteOffset', 0) + bv['byteLength']]
            fmt = 'png_pipe' if im.get('mimeType') == 'image/png' else 'webp_pipe'
            w, h = map(int, subprocess.check_output(['ffprobe', '-v', 'error', '-f', fmt, '-i', '-', '-select_streams', 'v:0', '-show_entries', 'stream=width,height', '-of', 'csv=p=0'], input=data).decode().strip().split(','))
            a = np.frombuffer(subprocess.run(['ffmpeg', '-v', 'error', '-f', fmt, '-i', '-', '-f', 'rawvideo', '-pix_fmt', 'rgba', '-'], input=data, capture_output=True, check=True).stdout, np.uint8).reshape(h, w, 4).astype(np.float64) / 255
            srgb = im['name'].endswith('base_color')
            if srgb: a[..., :3] = to_linear(a[..., :3])
            levels = []
            while True:
                o = a.copy()
                if srgb: o[..., :3] = to_srgb(o[..., :3])
                levels.append(astc(np.clip(np.rint(o * 255), 0, 255).astype(np.uint8), tmp))
                if a.shape[0] == 1: break
                a = a.reshape(a.shape[0] // 2, 2, a.shape[1] // 2, 2, 4).mean(axis=(1, 3))
            new[im['bufferView']] = ktx2(levels, w, h, srgb); im['mimeType'] = 'image/ktx2'; gpu += sum(map(len, levels))
            for t in g['textures']:
                e = t.get('extensions', {})
                if e.get('EXT_texture_webp', {}).get('source') == index or t.get('source') == index:
                    e.pop('EXT_texture_webp', None); t.pop('source', None); e['KHR_texture_basisu'] = {'source': index}; t['extensions'] = e
            print(f"{im['name']:22} {w} px, {len(levels)} levels, {len(data) / 1e6:.2f} -> {len(new[im['bufferView']]) / 1e6:.2f} MB")
    for k in ('extensionsUsed', 'extensionsRequired'):
        if 'KHR_texture_basisu' not in g.setdefault(k, []): g[k].append('KHR_texture_basisu')
        if not any('EXT_texture_webp' in t.get('extensions', {}) for t in g['textures']) and 'EXT_texture_webp' in g[k]: g[k].remove('EXT_texture_webp')
    parts, off = [], 0
    for i, bv in enumerate(g['bufferViews']):
        d = new.get(i, blob[bv.get('byteOffset', 0):bv.get('byteOffset', 0) + bv['byteLength']])
        off += -off % 16; parts.append(b'\0' * (off - sum(map(len, parts)))); bv['byteOffset'], bv['byteLength'] = off, len(d); parts.append(d); off += len(d)
    bin_ = b''.join(parts); bin_ += b'\0' * (-len(bin_) % 4); g['buffers'][0]['byteLength'] = len(bin_)
    js = json.dumps(g, separators=(',', ':')).encode(); js += b' ' * (-len(js) % 4)
    open(dst, 'wb').write(b'glTF' + struct.pack('<II', 2, 28 + len(js) + len(bin_)) + struct.pack('<I4s', len(js), b'JSON') + js + struct.pack('<I4s', len(bin_), b'BIN\0') + bin_)
    print(f'{dst}: {(28 + len(js) + len(bin_)) / 1e6:.1f} MB; ASTC data {gpu / 2**20:.0f} MiB (what the GPU holds for these maps)')

if __name__ == '__main__':
    main()
