#!/usr/bin/env python3
# SPDX-License-Identifier: AGPL-3.0-only
# Copyright 2026 Shortwav Labs
"""Writes THIRD-PARTY-NOTICES.txt for a FRACTURE package: every third-party component the plug-in
carries, with its licence text taken from the pinned sources in this checkout (and, on Windows, the
WebView2 SDK package the build used). Fails if a licence file is missing.

    packaging/assemble-notices.py OUT [--version X.Y.Z] [--webview2-license PATH]

The list covers what the build compiles (docs/RELEASE.md, Third-party components): a library JUCE
compiles but the linker may strip is listed anyway; a notice too many is harmless, one too few is not.
"""
import argparse
import os
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
J = 'third_party/JUCE/modules/'

# (component, version, licence, where, licence text file; None = the leading comment of the file)
COMPONENTS = [
    ('Beads DSP, by Emilie Gillet (beads.cc also credits Frederic Meslin and Oliver Rockstedt)', 'eurorack f4cfa769',
     'MIT', 'the audio engine', 'third_party/eurorack/beads/dsp/processor.cc'),
    ('stmlib, by Emilie Gillet', 'e3bd7c9c', 'MIT', 'the audio engine', 'third_party/eurorack/stmlib/LICENSE'),
    ('JUCE', '9.0.3 (be29c814)', 'AGPL-3.0-only (FRACTURE uses JUCE under the AGPLv3)', 'the plug-in framework',
     'third_party/JUCE/LICENSE.md'),
    ('VST3 SDK (bundled with JUCE)', '3.8.0', 'MIT', 'the VST3 plug-in', J + 'juce_audio_processors_headless/format_types/VST3_SDK/LICENSE.txt'),
    ('AudioUnitSDK (bundled with JUCE)', '1.1.0', 'Apache-2.0', 'the AU plug-in (macOS)', J + 'juce_audio_plugin_client/AU/AudioUnitSDK/LICENSE.txt'),
    ('zlib (bundled with JUCE)', '1.3.2', 'Zlib', 'JUCE core', J + 'juce_core/zip/zlib/LICENSE'),
    ('HarfBuzz (bundled with JUCE)', '14.2.1', 'MIT-Modern-Variant', 'JUCE graphics', J + 'juce_graphics/fonts/harfbuzz/COPYING'),
    ('SheenBidi (bundled with JUCE)', '2.9.0', 'Apache-2.0', 'JUCE graphics', J + 'juce_graphics/unicode/sheenbidi/LICENSE'),
    ('LunaSVG (bundled with JUCE)', '3.5.0', 'MIT', 'JUCE graphics', J + 'juce_graphics/drawables/lunasvg/LICENSE'),
    ('PlutoVG (bundled with JUCE)', '1.3.2', 'MIT', 'JUCE graphics', J + 'juce_graphics/drawables/lunasvg/plutovg/LICENSE'),
    ('libpng (bundled with JUCE)', '1.6.58', 'libpng-2.0', 'JUCE graphics', J + 'juce_graphics/image_formats/pnglib/LICENSE'),
    ('libjpeg, Independent JPEG Group (bundled with JUCE)', '10.0', 'IJG', 'JUCE graphics', J + 'juce_graphics/image_formats/jpglib/README'),
    ('libwebp (bundled with JUCE)', '1.6.0', 'BSD-3-Clause', 'JUCE graphics', J + 'juce_graphics/image_formats/libwebp/COPYING'),
    ('FLAC (bundled with JUCE)', '1.5.0', 'BSD-3-Clause', 'JUCE audio formats', J + 'juce_audio_formats/codecs/flac/Flac Licence.txt'),
    ('libogg (bundled with JUCE)', '1.3.6', 'BSD-3-Clause', 'JUCE audio formats', J + 'juce_audio_formats/codecs/ogg/COPYING'),
    ('libvorbis (bundled with JUCE)', '1.3.7', 'BSD-3-Clause', 'JUCE audio formats', J + 'juce_audio_formats/codecs/vorbis/COPYING'),
    ('Opus (bundled with JUCE)', '1.6.1', 'BSD-3-Clause', 'JUCE audio formats', J + 'juce_audio_formats/codecs/opus/opus/COPYING'),
    ('opusfile (bundled with JUCE)', '0.12-59-g6dfd29e', 'BSD-3-Clause', 'JUCE audio formats', J + 'juce_audio_formats/codecs/opus/opusfile/COPYING'),
    ('three.js', '0.187.0', 'MIT', "the editor page's 3D renderer", 'web/node_modules/three/LICENSE'),
    ('Doto typeface', 'Doto-Medium.ttf in web/fonts', 'OFL-1.1', "the editor page's display font", 'web/fonts/Doto-OFL.txt'),
]

NO_TEXT = [
    ('Studio Small 09 HDRI by Sergej Majboroda, Poly Haven (polyhaven.com), studio_small_09_2k.hdr', 'CC0-1.0',
     "the 3D pedal's lighting; CC0 requires no notice, credited with thanks"),
    ("Blender's built-in font (Bfont), Copyright NaN Holding BV, distributed with Blender (GPL-2.0-or-later)", 'credited',
     "the printed legends of the 3D pedal are outlines made with it in Blender; the font itself is not distributed"),
]


def leading_comment(path):
    lines = []
    with open(path, encoding='utf-8') as f:
        for line in f:
            if not line.startswith('//'):
                break
            lines.append(line[2:].rstrip()[1:] if line[2:3] == ' ' else line[2:].rstrip())
    return '\n'.join(lines).strip() + '\n'


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('out')
    ap.add_argument('--webview2-license', help='LICENSE.txt of the Microsoft.Web.WebView2 package (Windows builds); its NOTICE.txt beside it is included too')
    ap.add_argument('--version', help='the release version, for the corresponding-source reference')
    a = ap.parse_args()

    parts = [
        'FRACTURE: third-party notices\n',
        'FRACTURE is a Shortwav Labs adaptation of the Beads DSP. It is not affiliated with or endorsed by',
        'Mutable Instruments or Emilie Gillet; "Mutable Instruments" is a trademark of its owner. FRACTURE\'s',
        'own code and its pedal artwork are licensed under the GNU Affero General Public License, version 3 only',
        '(AGPL-3.0-only), in LICENSE next to this file. The components below keep their own licences. The',
        'Shortwav Labs name and symbol are trademarks reserved separately: no licence here grants a right to use',
        'them to suggest that a work comes from or is endorsed by Shortwav Labs. FRACTURE\'s modifications of',
        'the Beads and stmlib files are MIT, like those files.\n',
        'Corresponding source: https://github.com/shortwavlabs/fracture'
        + (f' at tag v{a.version} (https://github.com/shortwavlabs/fracture/tree/v{a.version})' if a.version else '') + '.',
        "The pedal artwork's editable source (a Blender file): "
        + (f'FRACTURE-{a.version}-pedal-source.zip, attached to https://github.com/shortwavlabs/fracture/releases/tag/v{a.version}'
           if a.version else 'the pedal-source archive attached to each release') + ' (docs/ASSET-SOURCE.md).\n',
    ]
    entries = list(COMPONENTS)
    if a.webview2_license:
        entries.append(('Microsoft WebView2 SDK (WebView2LoaderStatic.lib, statically linked)', '1.0.3485.44',
                        'BSD-3-Clause', 'the editor on Windows', a.webview2_license))
        notice = os.path.join(os.path.dirname(a.webview2_license), 'NOTICE.txt')
        if os.path.isfile(notice):
            entries.append(('Microsoft WebView2 SDK, its third-party notices', '1.0.3485.44', 'as listed', 'the SDK package', notice))
    for name, version, licence, where, _ in entries:
        parts.append(f'- {name} {version}: {licence}; {where}')
    for name, licence, note in NO_TEXT:
        parts.append(f'- {name}: {licence}; {note}')
    parts.append('')
    for name, version, licence, where, path in entries:
        full = path if os.path.isabs(path) else os.path.join(ROOT, path)
        if not os.path.isfile(full):
            sys.exit(f'assemble-notices: licence text missing: {path}')
        text = leading_comment(full) if full.endswith(('.cc', '.h')) else open(full, encoding='utf-8', errors='replace').read()
        parts += ['=' * 78, f'{name} {version} ({licence})', '=' * 78, text.rstrip() + '\n']
    with open(a.out, 'w', encoding='utf-8', newline='\n') as f:
        f.write('\n'.join(parts))
    print(f'assemble-notices: {len(entries)} licence texts -> {a.out}')


if __name__ == '__main__':
    main()
