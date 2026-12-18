#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Records where one release package came from (docs/RELEASE.md): source commit, run, toolchain, pinned inputs,
the package's SHA-256, and the checks the job ran. Writes provenance-<platform>.json and SHA256SUMS-<platform>.txt
next to the package. A record of what the job reported, not a signed attestation.

    scripts/release-provenance.py PACKAGE --platform macOS --build build-release [--production] --ran "ctest;auval;..."
"""
import argparse
import glob
import hashlib
import json
import os
import platform
import re
import subprocess

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def run(*cmd):
    try:
        return subprocess.run(cmd, capture_output=True, text=True, check=True).stdout.strip()
    except (OSError, subprocess.CalledProcessError):
        return 'unknown'


def sha256(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('package')
    ap.add_argument('--platform', required=True)
    ap.add_argument('--build', required=True, help='the CMake build folder')
    ap.add_argument('--ran', default='', help='checks run on these bytes, separated by ;')
    ap.add_argument('--production', action='store_true', help='the build embeds the pinned production asset')
    a = ap.parse_args()

    compiler = 'unknown'
    for f in glob.glob(os.path.join(a.build, 'CMakeFiles', '*', 'CMakeCXXCompiler.cmake')):
        text = open(f, encoding='utf-8').read()
        ids = dict(re.findall(r'set\(CMAKE_CXX_COMPILER_(ID|VERSION) "([^"]*)"\)', text))
        compiler = f"{ids.get('ID', '?')} {ids.get('VERSION', '?')}"
    lock = json.load(open(os.path.join(ROOT, 'web', 'package-lock.json'), encoding='utf-8'))
    server, repo, run_id = (os.environ.get(k, '') for k in ('GITHUB_SERVER_URL', 'GITHUB_REPOSITORY', 'GITHUB_RUN_ID'))
    pins = [l.split() for l in open(os.path.join(ROOT, 'packaging', 'production-assets.sha256'), encoding='utf-8')
            if l.strip() and not l.startswith('#')]
    name = os.path.basename(a.package)
    record = {
        'product': 'FRACTURE',
        'package': {'name': name, 'sha256': sha256(a.package), 'bytes': os.path.getsize(a.package)},
        'platform': a.platform,
        'source': {'repository': repo or 'shortwavlabs/fracture', 'commit': os.environ.get('GITHUB_SHA') or run('git', '-C', ROOT, 'rev-parse', 'HEAD'),
                   'ref': os.environ.get('GITHUB_REF', 'unknown')},
        'run': f'{server}/{repo}/actions/runs/{run_id}' if run_id else 'local',
        'runner': {'os': platform.platform(), 'image': os.environ.get('ImageOS', 'unknown') + ' ' + os.environ.get('ImageVersion', '')},
        'toolchain': {'cmake': run('cmake', '--version').splitlines()[0], 'cxx': compiler, 'node': run('node', '--version')},
        'inputs': {'juce': run('git', '-C', os.path.join(ROOT, 'third_party', 'JUCE'), 'rev-parse', 'HEAD'),
                   'three': lock['packages'].get('node_modules/three', {}).get('version', 'unknown'),
                   'production_assets': {n: d for d, n in pins} if a.production else 'none: the public flat editor'},
        'checks_ran': [c for c in a.ran.split(';') if c],
    }
    out = os.path.dirname(os.path.abspath(a.package))
    with open(os.path.join(out, f'provenance-{a.platform}.json'), 'w', encoding='utf-8', newline='\n') as f:
        json.dump(record, f, indent=2)
        f.write('\n')
    with open(os.path.join(out, f'SHA256SUMS-{a.platform}.txt'), 'w', encoding='utf-8', newline='\n') as f:
        f.write(f"{record['package']['sha256']}  {name}\n")
    print(f"{record['package']['sha256']}  {name}")


if __name__ == '__main__':
    main()
