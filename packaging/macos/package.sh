#!/bin/bash
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
# Builds FRACTURE-<version>-macOS-arm64.pkg from a build's Release bundles (docs/RELEASE.md, macOS).
#
#   packaging/macos/package.sh ARTEFACTS VERSION OUT [APP_IDENTITY INSTALLER_IDENTITY [KEYCHAIN]]
#
# ARTEFACTS is build/Fracture_artefacts/Release. With both identities: Developer ID signing (hardened runtime,
# secure timestamp) and a signed product archive, for notarization next. Without them: a rehearsal package whose
# bundles are signed ad hoc; it is never distributed. LICENSE is required for a signed package.
# Prints the package path on its last line.
set -euo pipefail
export COPYFILE_DISABLE=1   # no AppleDouble (._) files for extended attributes in the payload

root="$(cd "$(dirname "$0")/../.." && pwd)"
artefacts="$1" version="$2" out="$3" app_id="${4:-}" installer_id="${5:-}" keychain="${6:-}"
name=FRACTURE
pkg="$out/$name-$version-macOS-arm64.pkg"
work="$out/pkgwork"

if [[ -n "$app_id" && ( -z "$installer_id" || ! -f "$root/LICENSE" ) ]]; then
    echo "package.sh: a signed package needs both identities and a LICENSE file" >&2
    exit 1
fi

rm -rf "$work" "$pkg"
mkdir -p "$work/root/Components" "$work/root/VST3" "$work/components" "$work/plists"
ditto "$artefacts/AU/$name.component" "$work/root/Components/$name.component"
ditto "$artefacts/VST3/$name.vst3" "$work/root/VST3/$name.vst3"
[[ ! -e "$artefacts/Standalone" ]] || { echo "package.sh: $artefacts holds a Standalone; FRACTURE has none (a stale build tree?)" >&2; exit 1; }

# Licence and notices inside each bundle, before signing: a file added after codesign breaks the seal.
"${PYTHON:-python3}" "$root/packaging/assemble-notices.py" "$work/THIRD-PARTY-NOTICES.txt" --version "$version"
bundles=("$work/root/Components/$name.component" "$work/root/VST3/$name.vst3")
for bundle in "${bundles[@]}"; do
    mkdir -p "$bundle/Contents/Resources"
    install -m 644 "$work/THIRD-PARTY-NOTICES.txt" "$bundle/Contents/Resources/THIRD-PARTY-NOTICES.txt"
    if [[ -f "$root/LICENSE" ]]; then install -m 644 "$root/LICENSE" "$bundle/Contents/Resources/LICENSE"; fi
    xattr -cr "$bundle"   # no extended attributes: they become ._ files in the payload and upset codesign
    if [[ -n "$app_id" ]]; then
        codesign --force --timestamp --options runtime ${keychain:+--keychain "$keychain"} --sign "$app_id" "$bundle"
    else
        codesign --force --options runtime --sign - "$bundle"   # rehearsal: ad hoc
    fi
    codesign --verify --strict --verbose=2 "$bundle"
    test "$(lipo -archs "$bundle/Contents/MacOS/$name")" = arm64
done

# One component package per format. Not relocatable: an install always lands in /Library/Audio/Plug-Ins, even
# when a copy of the bundle exists elsewhere on the disk.
component() {   # root, install location, identifier, file
    local plist="$work/plists/${4%.pkg}.plist" i=0
    pkgbuild --analyze --root "$1" "$plist"
    while /usr/libexec/PlistBuddy -c "Print :$i" "$plist" > /dev/null 2>&1; do
        for key in BundleIsRelocatable BundleIsVersionChecked BundleHasStrictIdentifier; do
            /usr/libexec/PlistBuddy -c "Set :$i:$key false" "$plist" 2> /dev/null \
                || /usr/libexec/PlistBuddy -c "Add :$i:$key bool false" "$plist"
        done
        i=$((i + 1))
    done
    pkgbuild --root "$1" --identifier "$3" --version "$version" --install-location "$2" \
        --component-plist "$plist" --ownership recommended "$work/components/$4"
}
component "$work/root/Components" /Library/Audio/Plug-Ins/Components com.shortwavlabs.fracture.au.pkg FRACTURE-AU.pkg
component "$work/root/VST3" /Library/Audio/Plug-Ins/VST3 com.shortwavlabs.fracture.vst3.pkg FRACTURE-VST3.pkg

unsigned="$work/$name-unsigned.pkg"
productbuild --distribution "$root/packaging/macos/Distribution.xml" --resources "$root/packaging/macos/Resources" \
    --package-path "$work/components" \
    --identifier com.shortwavlabs.fracture.pkg --version "$version" "$unsigned"
if [[ -n "$installer_id" ]]; then
    productsign ${keychain:+--keychain "$keychain"} --sign "$installer_id" "$unsigned" "$pkg"
    pkgutil --check-signature "$pkg"
else
    mv "$unsigned" "$pkg"
fi
rm -f "$unsigned"

# What the package holds, and the installer's choices.
for c in "$work"/components/*.pkg; do echo "## $(basename "$c")"; pkgutil --payload-files "$c" | sort; done > "$work/payload-files.txt"
if grep -q '/\._' "$work/payload-files.txt"; then echo "package.sh: AppleDouble (._) files in the payload" >&2; exit 1; fi
for f in "./$name.component" "./$name.vst3" "./$name.component/Contents/Resources/THIRD-PARTY-NOTICES.txt" \
         "./$name.vst3/Contents/Resources/THIRD-PARTY-NOTICES.txt"; do
    grep -Fxq "$f" "$work/payload-files.txt" || { echo "package.sh: $f missing from the payload" >&2; exit 1; }
done
xar -tf "$pkg" | sort > "$work/archive-files.txt"
for f in FRACTURE-AU.pkg FRACTURE-VST3.pkg Resources/shortwav-labs-logo.png Resources/shortwav-labs-logo-white.png; do
    grep -Fxq "$f" "$work/archive-files.txt" || { echo "package.sh: $f missing from the product archive" >&2; exit 1; }
done
installer -showChoicesXML -pkg "$pkg" -target / > "$work/installer-choices.xml"
for i in 0 1; do
    c=":0:childItems:$i"
    id="$(/usr/libexec/PlistBuddy -c "Print $c:choiceIdentifier" "$work/installer-choices.xml")"
    for key in choiceIsVisible choiceIsEnabled choiceIsSelected; do
        v="$(/usr/libexec/PlistBuddy -c "Print $c:$key" "$work/installer-choices.xml")"
        [[ "$v" == true || "$v" == 1 ]] || { echo "package.sh: choice $id: $key is $v" >&2; exit 1; }
    done
    echo "choice $id: visible, enabled, selected"
done
echo "$pkg"
