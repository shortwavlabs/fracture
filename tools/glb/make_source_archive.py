#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Builds the pedal artwork's source archive for a release (docs/ASSET-SOURCE.md):

    tools/glb/make_source_archive.py <fracture_pedal.blend> <version> <out dir>

-> <out dir>/FRACTURE-<version>-pedal-source.zip with fracture_pedal.blend, README.md, LICENSE, Doto-OFL.txt and
SHA256SUMS. The archive is deterministic (fixed timestamps and order, no extra attributes, members stored without
compression so no zlib version can change them; the .blend is already compressed), so the same inputs give the same
bytes on any machine and its SHA-256 can be recorded in the repository before the release is published.
"""
import hashlib, os, sys, zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
README = """# FRACTURE {v}: the pedal artwork's editable source

`fracture_pedal.blend` is the editable source (the preferred form for modification) of the 3D pedal shown by
FRACTURE {v}'s editor: the files in the repository's `assets/pedal` were made from it. It is a sanitized,
self-contained copy of the approved Blender master: no linked libraries, no external files, no scripts.

- Open it with Blender 5.2.1 (other 5.x versions should work; the regeneration was checked with 5.2.1 only).
- Packed inside: the *Studio Small 09* HDRI (Poly Haven, CC0-1.0) and the Doto font (SIL OFL 1.1, `Doto-OFL.txt`).
  The printed legends use Blender's built-in font, which Blender provides.
- To regenerate the runtime files: the scripts in `tools/glb` of https://github.com/shortwavlabs/fracture at tag
  v{v}, as `docs/ASSET-SOURCE.md` there describes (`tools/glb/regenerate.sh fracture_pedal.blend <out dir>`).

Licence: GNU Affero General Public License, version 3 only (AGPL-3.0-only), in `LICENSE`; the HDRI is CC0-1.0 and
the Doto font OFL-1.1. Copyright 2026 Shortwav Labs. The Shortwav Labs name and symbol are trademarks, not licensed
here (BRANDING.md in the repository). SHA256SUMS lists every other file of this archive.
"""

def main(blend, version, out):
    files = [
        ('fracture_pedal.blend', open(blend, 'rb').read()),
        ('README.md', README.format(v=version).encode()),
        ('LICENSE', open(os.path.join(ROOT, 'LICENSE'), 'rb').read()),
        ('Doto-OFL.txt', open(os.path.join(ROOT, 'web', 'fonts', 'Doto-OFL.txt'), 'rb').read()),
    ]
    sums = ''.join(f'{hashlib.sha256(d).hexdigest()}  {n}\n' for n, d in files).encode()
    files.append(('SHA256SUMS', sums))
    os.makedirs(out, exist_ok=True)
    path = os.path.join(out, f'FRACTURE-{version}-pedal-source.zip')
    with zipfile.ZipFile(path, 'w', zipfile.ZIP_STORED) as z:
        for name, data in files:
            info = zipfile.ZipInfo(f'FRACTURE-{version}-pedal-source/{name}', date_time=(2026, 1, 1, 0, 0, 0))
            info.compress_type, info.create_system, info.external_attr = zipfile.ZIP_STORED, 3, 0o644 << 16
            z.writestr(info, data)
    print(hashlib.sha256(open(path, 'rb').read()).hexdigest(), path)
    print(sums.decode(), end='')

if __name__ == '__main__':
    main(*sys.argv[1:4])
