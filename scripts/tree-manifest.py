#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Whole-tree manifest of a plug-in bundle, and its digest.

One line per entry below ROOT, sorted by depth, then path (as the P0 records
in ops/releases/0.1.0-p0, which this reproduces byte for byte):
    dir  <mode> -              <path>
    file <mode> <sha256>       <path>
    link <mode> -> <target>    <path>
The tree digest is the SHA-256 of that text. Two bundles with the same digest
match in paths, contents, permission bits and symlinks.

    scripts/tree-manifest.py ROOT [OUT]    manifest to OUT (or stdout); digest to stderr
"""
import hashlib
import os
import stat
import sys


def manifest(root):
    lines = []
    for dirpath, dirnames, filenames in os.walk(root, followlinks=False):
        for name in dirnames + filenames:
            path = os.path.join(dirpath, name)
            rel = os.path.relpath(path, root)
            st = os.lstat(path)
            mode = "0o%o" % stat.S_IMODE(st.st_mode)
            if stat.S_ISLNK(st.st_mode):
                lines.append((rel, "link %s -> %s %s" % (mode, os.readlink(path), rel)))
            elif stat.S_ISDIR(st.st_mode):
                lines.append((rel, "dir %s - %s" % (mode, rel)))
            elif stat.S_ISREG(st.st_mode):
                h = hashlib.sha256()
                with open(path, "rb") as f:
                    for chunk in iter(lambda: f.read(1 << 20), b""):
                        h.update(chunk)
                lines.append((rel, "file %s %s %s" % (mode, h.hexdigest(), rel)))
            else:
                raise SystemExit("unsupported entry: %s" % path)
    lines.sort(key=lambda entry: (entry[0].count(os.sep), entry[0]))
    return "".join(line + "\n" for _, line in lines)


def main():
    if len(sys.argv) not in (2, 3) or not os.path.isdir(sys.argv[1]):
        raise SystemExit(__doc__)
    text = manifest(sys.argv[1])
    if len(sys.argv) == 3:
        with open(sys.argv[2], "w") as f:
            f.write(text)
    else:
        sys.stdout.write(text)
    sys.stderr.write(hashlib.sha256(text.encode()).hexdigest() + "\n")


if __name__ == "__main__":
    main()
