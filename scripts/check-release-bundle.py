#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Checks a FRACTURE plug-in bundle before and after signing (docs/RELEASE.md).

    scripts/check-release-bundle.py BUNDLE --version X.Y.Z [--assets DIR] [--flat]

- the bundle's version (Info.plist on macOS, moduleinfo.json for a VST3 elsewhere) is X.Y.Z;
- an AU is `aufx Frct SwLb`;
- with --assets: every file pinned in packaging/production-assets.sha256 has its pinned hash in DIR, and the
  plug-in binary contains it byte for byte (JUCE embeds the editor page's files verbatim);
- with --flat: the binary contains no glTF asset (the public build).
Exit 0 when every check passes, 1 otherwise.
"""
import argparse
import hashlib
import os
import plistlib
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PINS = os.path.join(ROOT, 'packaging', 'production-assets.sha256')
BINARIES = ['Contents/MacOS/FRACTURE', 'Contents/x86_64-win/FRACTURE.vst3', 'Contents/x86_64-linux/FRACTURE.so']


def pins():
    with open(PINS, encoding='utf-8') as f:
        return [line.split() for line in f if line.strip() and not line.startswith('#')]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('bundle')
    ap.add_argument('--version', required=True)
    ap.add_argument('--assets')
    ap.add_argument('--flat', action='store_true')
    a = ap.parse_args()
    failures = []

    def check(ok, what):
        print(('  ok    ' if ok else '  FAIL  ') + what)
        if not ok:
            failures.append(what)

    binary = next((os.path.join(a.bundle, b) for b in BINARIES if os.path.isfile(os.path.join(a.bundle, b))), None)
    check(binary is not None, f'plug-in binary found in {a.bundle}')
    if binary is None:
        sys.exit(1)

    plist = os.path.join(a.bundle, 'Contents/Info.plist')
    info = plistlib.load(open(plist, 'rb')) if os.path.isfile(plist) else {}
    if info:
        check(info.get('CFBundleShortVersionString') == a.version, f'Info.plist version {info.get("CFBundleShortVersionString")} = {a.version}')
        check(info.get('CFBundleIdentifier') == 'com.shortwavlabs.fracture', f'bundle ID {info.get("CFBundleIdentifier")}')
    if a.bundle.rstrip('/\\').endswith('.component'):
        c = (info.get('AudioComponents') or [{}])[0]
        check((c.get('type'), c.get('subtype'), c.get('manufacturer')) == ('aufx', 'Frct', 'SwLb'),
              f'AU identity {c.get("type")} {c.get("subtype")} {c.get("manufacturer")}')
    moduleinfo = os.path.join(a.bundle, 'Contents/Resources/moduleinfo.json')
    if os.path.isfile(moduleinfo):
        # JUCE writes it with trailing commas (JSON5), so read the one field rather than parse it.
        m = re.search(r'"Version"\s*:\s*"([^"]*)"', open(moduleinfo, encoding='utf-8').read())
        v = m.group(1) if m else None
        check(v == a.version, f'moduleinfo.json version {v} = {a.version}')

    data = open(binary, 'rb').read()
    if a.assets:
        for digest, name in pins():
            path = os.path.join(a.assets, name)
            content = open(path, 'rb').read() if os.path.isfile(path) else None
            check(content is not None and hashlib.sha256(content).hexdigest() == digest,
                  f'{name}: pinned sha256 {digest[:12]}…')
            check(content is not None and data.find(content) >= 0, f'{name}: embedded byte for byte in the binary')
    if a.flat:
        check(data.find(b'glTF\x02\x00\x00\x00') < 0, 'no glTF 2.0 asset embedded (public build)')

    print(f'check-release-bundle: {"PASS" if not failures else "FAIL (" + str(len(failures)) + ")"} {a.bundle}')
    sys.exit(1 if failures else 0)


if __name__ == '__main__':
    main()
