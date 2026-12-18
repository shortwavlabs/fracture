#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# One Phase D.1 experiment on the harness as built (macOS, test only): the editor's memory at the largest window with
# a test look, and its views against the frozen oracle (tools/glb/oracle_compare.py).
#
#   tests/d1_experiment.sh <name> '<look json, or {}>' <oracle dir> <evidence dir> <capture dir>
#
# D1_SCREEN=1 captures the default state only (a first look; an adopted change is run in full).
# Writes <evidence>/<name>/{memory.txt,compare.txt,compare.json}; the captures stay in <capture>/<name>.
set -u
name=$1 look=$2 oracle=$3 ev=$4/$1 cap=$5/$1
here=$(cd "$(dirname "$0")/.." && pwd)
app=$here/build/fracture_editor_harness.app
mkdir -p "$ev" "$cap"
sh "$here/tests/webkit_footprint_series.sh" "$app" --bench --size 3 --look "$look" > "$ev/memory.txt" 2>&1
# the editor idle: the content process's footprint in the last samples before the harness quits
awk '$1 ~ /^[0-9]+$/ && NF > 4 { for (i = 5; i <= NF; i++) if ($i ~ /^WebContent:/) { split($i, a, ":"); v[++n] = a[2] } } END { printf "idle WebContent MB (last 3 samples): %s %s %s\n", v[n-2], v[n-1], v[n] }' "$ev/memory.txt" | tee "$ev/idle.txt"
grep -o '"load":{[^}]*}' "$ev/memory.txt" | head -1
"$app/Contents/MacOS/fracture_editor_harness" --shots "$cap/default" --settle 4000 --tiles --look "$look" > "$ev/shots_default.log" 2>&1 || echo "default capture failed"
[ -n "${D1_SCREEN:-}" ] || "$app/Contents/MacOS/fracture_editor_harness" --shots "$cap/moved" --settle 4000 --tiles --look "$look" --set autoGain=1,freeze=1,quality=0.667,bypass=1,pitch=0.9,mix=0.1 > "$ev/shots_moved.log" 2>&1 || echo "moved capture failed"
python3 -B "$here/tools/glb/oracle_compare.py" "$oracle" "$cap" --json "$ev/compare.json" > "$ev/compare.txt" 2>&1
echo "compare exit $?"
grep -v " macro " "$ev/compare.txt" | tail -12
grep " macro " "$ev/compare.txt" | sort -k5 -n -r | head -3
