#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Memory and teardown of the web editor in real WKWebViews (macOS, test only): runs the editor harness with K open
# editors, samples the physical footprint of the harness and of every WebKit helper process it started (WebContent,
# GPU, Networking: by process id, the ones absent before the run), then checks that no helper outlives the harness.
# Footprint is what the OS charges, GPU-private surfaces included ("(graphics)"); RSS misses most of a WebGL page.
#
#   tests/webkit_footprint.sh <harness.app> <instances> <sample at s> [harness options...]
#
# The harness switches off WebKit's window occlusion detection (test-only SPI), so a covered window or a locked
# screen does not stop the page's rendering; it says so if it cannot.
set -eu
app=$1 k=$2 at=$3
shift 3
helpers() { pgrep -f 'com\.apple\.WebKit\.(WebContent|GPU|Networking)' | sort || true; }
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
helpers > "$tmp/before"
"$app/Contents/MacOS/fracture_editor_harness" --instances "$k" --quit-after $((at + 2)) "$@" > /dev/null &
harness=$!
sleep "$at"
helpers > "$tmp/now"
new=$(comm -13 "$tmp/before" "$tmp/now")
total=0
for pid in $harness $new; do
    line=$(footprint "$pid" 2>/dev/null | grep -m1 'Footprint:' || true)
    [ -n "$line" ] || { echo "pid $pid: footprint unavailable"; continue; }
    mb=$(echo "$line" | awk '{ for (i = 1; i <= NF; i++) if ($i == "Footprint:") { v = $(i + 1); u = $(i + 2) }
                               if (u == "KB") v /= 1024; if (u == "GB") v *= 1024; printf "%.1f", v }')
    echo "$(ps -o comm= -p "$pid" | sed 's|.*/||') [$pid]: $mb MB"
    total=$(echo "$total + $mb" | bc)
done
echo "editors $k: total $total MB (harness + $(echo $new | wc -w | tr -d ' ') WebKit helpers)"
wait "$harness"
sleep 3
left=0
for pid in $new; do kill -0 "$pid" 2> /dev/null && left=$((left + 1)); done
echo "after quit: $left of $(echo $new | wc -w | tr -d ' ') helpers still running"
[ "$left" -eq 0 ]
