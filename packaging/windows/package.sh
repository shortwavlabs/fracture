#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Builds FRACTURE-<version>-Windows-x64.zip from a build's Release VST3 (docs/RELEASE.md, Windows). Run from Git
# Bash after signing: Authenticode signs the DLL inside the bundle, so the files added here do not touch it.
#   packaging/windows/package.sh ARTEFACTS VERSION OUT WEBVIEW2_LICENSE [--require-license]
# Prints the archive path on its last line.
set -euo pipefail
root="$(cd "$(dirname "$0")/../.." && pwd)"
artefacts="$1" version="$2" out="$3" webview2_license="$4"
name="FRACTURE-$version-Windows-x64"
stage="$out/$name"
if [[ "${5:-}" == --require-license && ! -f "$root/LICENSE" ]]; then echo "package.sh: no LICENSE" >&2; exit 1; fi
[[ ! -e "$artefacts/Standalone" ]] || { echo "package.sh: $artefacts holds a Standalone; FRACTURE has none (a stale build tree?)" >&2; exit 1; }
rm -rf "$stage" "$out/$name.zip"
mkdir -p "$stage"
cp -R "$artefacts/VST3/FRACTURE.vst3" "$stage/"
"${PYTHON:-python3}" "$root/packaging/assemble-notices.py" "$stage/THIRD-PARTY-NOTICES.txt" --webview2-license "$webview2_license" --version "$version"
mkdir -p "$stage/FRACTURE.vst3/Contents/Resources"
cp "$stage/THIRD-PARTY-NOTICES.txt" "$stage/FRACTURE.vst3/Contents/Resources/THIRD-PARTY-NOTICES.txt"
if [[ -f "$root/LICENSE" ]]; then cp "$root/LICENSE" "$stage/LICENSE"; cp "$root/LICENSE" "$stage/FRACTURE.vst3/Contents/Resources/LICENSE"; fi
cp "$root/packaging/windows/README.txt" "$stage/README.txt"
(cd "$stage" && 7z a -tzip "../$name.zip" ./* > /dev/null)
7z l "$out/$name.zip" > "$out/archive-files-windows.txt"
# 7z lists with backslashes and CRLF: match without anchors.
for f in 'README.txt' 'THIRD-PARTY-NOTICES.txt' 'FRACTURE.vst3\Contents\x86_64-win\FRACTURE.vst3'; do
    grep -Fq "$f" "$out/archive-files-windows.txt" || { echo "package.sh: $f missing" >&2; exit 1; }
done
rm -rf "$stage"
echo "$out/$name.zip"
