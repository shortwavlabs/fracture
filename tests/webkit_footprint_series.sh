#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# The footprint over time of the WebKit helpers a harness run starts (macOS, test only): one line a second while the
# harness lives, "<seconds> <helpers> <total MB> [<name>:<MB> ...]". For what stays after an editor closes while its
# process goes on (as a host's does), and for --bench --drop-textures.
#
#   tests/webkit_footprint_series.sh <harness.app> <harness options...>
set -eu
app=$1
shift
helpers() { pgrep -f 'com\.apple\.WebKit\.(WebContent|GPU|Networking)' | sort || true; }
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
helpers > "$tmp/before"
"$app/Contents/MacOS/fracture_editor_harness" "$@" > "$tmp/out" &
harness=$!
t=0
while kill -0 "$harness" 2> /dev/null; do
    helpers > "$tmp/now"
    line="" total=0 n=0
    for pid in $(comm -13 "$tmp/before" "$tmp/now"); do
        mb=$(footprint "$pid" 2> /dev/null | awk '/Footprint:/ { for (i = 1; i <= NF; i++) if ($i == "Footprint:") { v = $(i + 1); u = $(i + 2) }
                                                   if (u == "KB") v /= 1024; if (u == "GB") v *= 1024; printf "%.0f", v; exit }')
        [ -n "$mb" ] || continue
        name=$(ps -o comm= -p "$pid" | sed 's|.*WebKit\.||')
        line="$line $name:$mb" total=$((total + mb)) n=$((n + 1))
    done
    echo "$(date +%s)000 $t $n $total$line"
    t=$((t + 1))
    sleep 1
done
wait "$harness" || true
cat "$tmp/out"
