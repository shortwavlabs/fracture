#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Builds FRACTURE-<version>-Linux-x86_64.tar.gz from a build's Release VST3 (docs/RELEASE.md, Linux).
#   packaging/linux/package.sh ARTEFACTS VERSION OUT [--require-license]
# Prints the archive path on its last line.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
artefacts="$1" version="$2" out="$3"
name="FRACTURE-$version-Linux-x86_64"
stage="$out/$name"
if [[ "${4:-}" == --require-license && ! -f "$root/LICENSE" ]]; then echo "package.sh: no LICENSE" >&2; exit 1; fi
[[ ! -e "$artefacts/Standalone" ]] || { echo "package.sh: $artefacts holds a Standalone; FRACTURE has none (a stale build tree?)" >&2; exit 1; }
rm -rf "$stage" "$out/$name.tar.gz"
mkdir -p "$stage"
cp -R "$artefacts/VST3/FRACTURE.vst3" "$stage/"
"${PYTHON:-python3}" "$root/packaging/assemble-notices.py" "$stage/THIRD-PARTY-NOTICES.txt" --version "$version"
mkdir -p "$stage/FRACTURE.vst3/Contents/Resources"
install -m 644 "$stage/THIRD-PARTY-NOTICES.txt" "$stage/FRACTURE.vst3/Contents/Resources/THIRD-PARTY-NOTICES.txt"
if [[ -f "$root/LICENSE" ]]; then
    install -m 644 "$root/LICENSE" "$stage/LICENSE"
    install -m 644 "$root/LICENSE" "$stage/FRACTURE.vst3/Contents/Resources/LICENSE"
fi
install -m 755 "$root/packaging/linux/install.sh" "$stage/install.sh"
install -m 644 "$root/packaging/linux/README.txt" "$stage/README.txt"
tar -C "$out" -czf "$out/$name.tar.gz" "$name"
tar -tzf "$out/$name.tar.gz" | sort > "$out/archive-files-linux.txt"
for f in "$name/install.sh" "$name/README.txt" "$name/THIRD-PARTY-NOTICES.txt" "$name/FRACTURE.vst3/Contents/x86_64-linux/FRACTURE.so"; do
    grep -Fxq "$f" "$out/archive-files-linux.txt" || { echo "package.sh: $f missing" >&2; exit 1; }
done
rm -rf "$stage"
echo "$out/$name.tar.gz"
