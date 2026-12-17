#!/bin/sh
# Uploads files to a GitHub release by its numeric ID: the draft the release workflow created (docs/RELEASE.md).
# Release workflow only. Needs GH_TOKEN (contents: write) and GITHUB_REPOSITORY; uses curl alone, so it also runs
# in the Linux container. Refuses to replace an existing asset (GitHub answers 422).
#   scripts/upload-release-asset.sh RELEASE_ID FILE...
set -eu
id="$1"; shift
for f in "$@"; do
    name="$(basename "$f")"
    code="$(curl -sS -o /dev/null -w '%{http_code}' -X POST \
        -H "Authorization: Bearer $GH_TOKEN" -H "Accept: application/vnd.github+json" \
        -H "Content-Type: application/octet-stream" --data-binary "@$f" \
        "https://uploads.github.com/repos/$GITHUB_REPOSITORY/releases/$id/assets?name=$name")"
    [ "$code" = 201 ] || { echo "upload-release-asset: $name: HTTP $code" >&2; exit 1; }
    echo "uploaded $name to release $id"
done
