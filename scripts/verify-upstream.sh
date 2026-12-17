#!/bin/sh
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Fetch the pinned eurorack and stmlib revisions into a temporary directory and
# check that third_party/eurorack is byte-identical to them (SHA256SUMS).
set -eu
EURORACK=f4cfa7697095a28d292bff758beb51deb49b5a86
STMLIB=e3bd7c9cc00e4364166f9905c0509b6ffd0535ec

root=$(cd "$(dirname "$0")/.." && pwd)
sums="$root/third_party/eurorack/SHA256SUMS"
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT

git clone -q --filter=blob:none --no-checkout https://github.com/pichenettes/eurorack.git "$tmp/eurorack"
git -C "$tmp/eurorack" checkout -q "$EURORACK" -- beads README.md
pinned=$(git -C "$tmp/eurorack" ls-tree "$EURORACK" stmlib | awk '{print $3}')
[ "$pinned" = "$STMLIB" ] || { echo "eurorack pins stmlib $pinned, expected $STMLIB" >&2; exit 1; }

git clone -q --filter=blob:none --no-checkout https://github.com/pichenettes/stmlib.git "$tmp/eurorack/stmlib"
git -C "$tmp/eurorack/stmlib" checkout -q "$STMLIB" -- .

(cd "$tmp/eurorack" && shasum -a 256 -c --quiet "$sums")
(cd "$root/third_party/eurorack" && shasum -a 256 -c --quiet SHA256SUMS)
echo "third_party/eurorack matches eurorack@$EURORACK and stmlib@$STMLIB"
