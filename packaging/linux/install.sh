#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Installs FRACTURE (VST3) for the current user (~/.vst3), or for all users with --system
# (/usr/lib/vst3, run with sudo). Replaces an existing copy; user presets are not touched.
set -eu
cd "$(dirname "$0")"

case "${1:-}" in
    "") DEST="$HOME/.vst3" ;;
    --system) DEST=/usr/lib/vst3 ;;
    *) echo "usage: $0 [--system]" >&2; exit 2 ;;
esac

mkdir -p "$DEST"
rm -rf "$DEST/FRACTURE.vst3"
cp -R FRACTURE.vst3 "$DEST/"
echo "Installed $DEST/FRACTURE.vst3"

# The editor is a web view: it needs WebKitGTK 4.1 (or 4.0) at run time. Audio works without it.
if ! /sbin/ldconfig -p 2>/dev/null | grep -qE 'libwebkit2gtk-4\.(1\.so\.0|0\.so\.37)'; then
    echo "Note: WebKitGTK was not found; the plug-in's editor needs it (see README.txt)."
fi
