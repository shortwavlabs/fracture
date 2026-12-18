#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Release checks for .github/workflows/release.yml (docs/RELEASE.md). Standard library only.

    release_checks.py tag-absent  --remote URL --tag vX.Y.Z               0 confirmed absent, 1 exists, 2 unknown
    release_checks.py no-release  --repo OWNER/NAME --tag vX.Y.Z          0 none (drafts included), 1 exists, 2 unknown
    release_checks.py verify-draft --repo R --id ID --tag T --sha SHA     0 the intended draft, 1 not it, 2 unknown
    release_checks.py upload --repo R --id ID --tag T --sha SHA FILE...   verifies the draft before each file, then uploads
    release_checks.py --self-test                                         offline negative and positive cases

Every answer that cannot be established is "unknown" (exit 2), and the workflow stops on it: a failed query never
counts as "absent". The API calls need GH_TOKEN. Nothing here publishes a release or creates a tag.
"""
import argparse
import json
import os
import re
import subprocess
import sys
import tempfile
import urllib.error
import urllib.parse
import urllib.request

API = 'https://api.github.com'
EXISTS, ABSENT, UNKNOWN = 'exists', 'absent', 'unknown'


def tag_state(remote, tag, run=subprocess.run):
    """git ls-remote --exit-code returns 0 when the ref exists, 2 when the remote answered and has none; anything
    else (network, authentication, a wrong URL) leaves the question open."""
    ref = f'refs/tags/{tag}'
    try:
        r = run(['git', 'ls-remote', '--exit-code', '--tags', remote, ref], capture_output=True, text=True, timeout=60,
                env={**os.environ, 'GIT_TERMINAL_PROMPT': '0'})
    except (OSError, subprocess.SubprocessError):
        return UNKNOWN
    if r.returncode == 0 and any(line.split('\t')[-1] in (ref, ref + '^{}') for line in r.stdout.splitlines()):
        return EXISTS
    if r.returncode == 2 and not r.stdout.strip():
        return ABSENT
    return UNKNOWN


def request(url, token, method='GET', data=None, content_type=None):
    req = urllib.request.Request(url, data=data, method=method, headers={
        'Authorization': f'Bearer {token}', 'Accept': 'application/vnd.github+json',
        'X-GitHub-Api-Version': '2022-11-28', **({'Content-Type': content_type} if content_type else {})})
    with urllib.request.urlopen(req, timeout=300) as resp:
        return resp.status, resp.headers.get('Link', ''), resp.read()


def next_link(link_header):
    m = re.search(r'<([^>]+)>;\s*rel="next"', link_header or '')
    return m.group(1) if m else None


def all_releases(repo, token, fetch=None):
    """Every release, drafts included (they are listed to a token with push access), across every page."""
    fetch = fetch or (lambda url: request(url, token))
    url, out = f'{API}/repos/{repo}/releases?per_page=100', []
    while url:
        status, link, body = fetch(url)
        if status != 200:
            raise RuntimeError(f'HTTP {status} listing releases')
        out += json.loads(body)
        url = next_link(link)
    return out


def release_state(repo, tag, token, fetch=None):
    try:
        return EXISTS if any(r.get('tag_name') == tag for r in all_releases(repo, token, fetch)) else ABSENT
    except (OSError, ValueError, RuntimeError, urllib.error.URLError):
        return UNKNOWN


def draft_problems(rel, repo, tag, sha):
    """Why `rel` is not the draft this run may write to; [] when it is."""
    problems = []
    if not rel.get('url', '').startswith(f'{API}/repos/{repo}/releases/'):
        problems.append(f'belongs to another repository: {rel.get("url")}')
    if rel.get('draft') is not True:
        problems.append('is not a draft (published releases are never touched)')
    if rel.get('tag_name') != tag:
        problems.append(f'is for tag {rel.get("tag_name")}, not {tag}')
    if rel.get('target_commitish') != sha:
        problems.append(f'targets {rel.get("target_commitish")}, not {sha}')
    if not str(rel.get('name', '')).startswith('FRACTURE '):
        problems.append(f'is not a FRACTURE release: {rel.get("name")!r}')
    return problems


def get_release(repo, rid, token):
    status, _, body = request(f'{API}/repos/{repo}/releases/{int(rid)}', token)
    if status != 200:
        raise RuntimeError(f'HTTP {status} reading release {rid}')
    return json.loads(body)


def verify(repo, rid, tag, sha, token):
    try:
        rel = get_release(repo, rid, token)
    except (OSError, ValueError, RuntimeError, urllib.error.URLError) as e:
        print(f'verify-draft: unknown: {e}', file=sys.stderr)
        return 2, None
    problems = draft_problems(rel, repo, tag, sha)
    for p in problems:
        print(f'verify-draft: release {rid} {p}', file=sys.stderr)
    return (1 if problems else 0), rel


def upload(repo, rid, tag, sha, files, token):
    for path in files:
        code, rel = verify(repo, rid, tag, sha, token)     # again before every file
        if code:
            return code
        name = os.path.basename(path)
        if any(a.get('name') == name for a in rel.get('assets', [])):
            print(f'upload: {name} is already attached; a candidate is never changed in place', file=sys.stderr)
            return 1
        url = rel['upload_url'].split('{')[0] + '?' + urllib.parse.urlencode({'name': name})
        with open(path, 'rb') as f:
            status, _, _ = request(url, token, 'POST', f.read(), 'application/octet-stream')
        if status != 201:
            print(f'upload: {name}: HTTP {status}', file=sys.stderr)
            return 1
        print(f'uploaded {name} to draft {rid} ({tag} at {sha[:12]})')
    return 0


def self_test():
    ok = []

    def check(cond, what):
        ok.append(bool(cond))
        print(('  ok    ' if cond else '  FAIL  ') + what)

    with tempfile.TemporaryDirectory() as d:
        g = lambda *a: subprocess.run(['git', '-C', d, *a], check=True, capture_output=True)
        g('init', '-q'); g('-c', 'user.name=t', '-c', 'user.email=t@t', 'commit', '-q', '--allow-empty', '-m', 't')
        g('tag', 'v9.9.9')
        check(tag_state(d, 'v9.9.9') == EXISTS, 'tag-absent: an existing tag is "exists"')
        check(tag_state(d, 'v1.0.0') == ABSENT, 'tag-absent: a missing tag on a reachable remote is "absent"')
        check(tag_state(os.path.join(d, 'no-such-remote'), 'v1.0.0') == UNKNOWN, 'tag-absent: an unreachable remote is "unknown", not "absent"')
    fake = lambda rc, out='': (lambda *a, **k: subprocess.CompletedProcess(a, rc, out, ''))
    check(tag_state('r', 'v1.0.0', fake(128)) == UNKNOWN, 'tag-absent: git failing (128, auth or network) is "unknown"')
    check(tag_state('r', 'v1.0.0', fake(0, '')) == UNKNOWN, 'tag-absent: success without the ref is "unknown"')

    pages = {f'{API}/repos/o/r/releases?per_page=100': (200, f'<{API}/p2>; rel="next"', json.dumps([{'tag_name': 'v0.1.0'}] * 100)),
             f'{API}/p2': (200, '', json.dumps([{'tag_name': 'v1.0.0', 'draft': True}]))}
    check(release_state('o/r', 'v1.0.0', 't', pages.__getitem__) == EXISTS, 'no-release: a draft on page 2 is found (pagination)')
    check(release_state('o/r', 'v2.0.0', 't', pages.__getitem__) == ABSENT, 'no-release: absent across every page')
    check(release_state('o/r', 'v1.0.0', 't', lambda url: (500, '', b'')) == UNKNOWN, 'no-release: an API error is "unknown"')
    bad_json = lambda url: (200, '', b'not json')
    check(release_state('o/r', 'v1.0.0', 't', bad_json) == UNKNOWN, 'no-release: an unreadable answer is "unknown"')

    good = {'url': f'{API}/repos/o/r/releases/7', 'draft': True, 'tag_name': 'v1.0.0', 'target_commitish': 'abc',
            'name': 'FRACTURE 1.0.0 (candidate, not published)'}
    check(draft_problems(good, 'o/r', 'v1.0.0', 'abc') == [], 'verify-draft: the intended draft passes')
    for change, what in (({'draft': False}, 'a published release'), ({'tag_name': 'v0.9.0'}, 'another version'),
                         ({'target_commitish': 'def'}, 'another source revision'),
                         ({'url': f'{API}/repos/x/y/releases/7'}, 'another repository'), ({'name': 'Other 1.0.0'}, 'another product')):
        check(draft_problems({**good, **change}, 'o/r', 'v1.0.0', 'abc') != [], f'verify-draft: refuses {what}')
    passed = all(ok)
    print(f'release_checks self-test: {"PASS" if passed else "FAIL"} ({sum(ok)}/{len(ok)})')
    return 0 if passed else 1


def main():
    if sys.argv[1:] == ['--self-test']:
        sys.exit(self_test())
    ap = argparse.ArgumentParser()
    sub = ap.add_subparsers(dest='cmd', required=True)
    t = sub.add_parser('tag-absent'); t.add_argument('--remote', required=True); t.add_argument('--tag', required=True)
    n = sub.add_parser('no-release'); n.add_argument('--repo', required=True); n.add_argument('--tag', required=True)
    for name in ('verify-draft', 'upload'):
        p = sub.add_parser(name)
        for opt in ('--repo', '--id', '--tag', '--sha'):
            p.add_argument(opt, required=True)
        if name == 'upload':
            p.add_argument('files', nargs='+')
    a = ap.parse_args()
    token = os.environ.get('GH_TOKEN', '')
    if a.cmd == 'tag-absent':
        s = tag_state(a.remote, a.tag)
        print(f'tag {a.tag}: {s}')
        sys.exit({ABSENT: 0, EXISTS: 1}.get(s, 2))
    if not token:
        print(f'{a.cmd}: GH_TOKEN is not set: unknown', file=sys.stderr)
        sys.exit(2)
    if a.cmd == 'no-release':
        s = release_state(a.repo, a.tag, token)
        print(f'release {a.tag}: {s}')
        sys.exit({ABSENT: 0, EXISTS: 1}.get(s, 2))
    if a.cmd == 'verify-draft':
        code, _ = verify(a.repo, a.id, a.tag, a.sha, token)
        print(f'draft {a.id}: {"verified" if code == 0 else "REFUSED" if code == 1 else "unknown"}')
        sys.exit(code)
    sys.exit(upload(a.repo, a.id, a.tag, a.sha, a.files, token))


if __name__ == '__main__':
    main()
