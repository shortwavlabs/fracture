#!/usr/bin/env python3
"""Writes THIRD-PARTY-NOTICES.txt for a FRACTURE package: every third-party component the plug-in
carries, with its licence text taken from the pinned sources in this checkout (and, on Windows, the
WebView2 SDK package the build used). Fails if a licence file is missing.

    packaging/assemble-notices.py OUT [--webview2-license PATH]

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
    ap.add_argument('--webview2-license', help='LICENSE.txt of the Microsoft.Web.WebView2 package (Windows builds)')
    a = ap.parse_args()

    parts = [
        'FRACTURE: third-party notices\n',
        'FRACTURE is a Shortwav Labs adaptation of the Beads DSP. It is not affiliated with or endorsed by',
        'Mutable Instruments or Emilie Gillet; "Mutable Instruments" is a trademark of its owner. FRACTURE\'s',
        'own licence is in LICENSE, next to this file. The components below keep their own licences.\n',
    ]
    entries = list(COMPONENTS)
    if a.webview2_license:
        entries.append(('Microsoft WebView2 SDK (WebView2LoaderStatic.lib, statically linked)', '1.0.3485.44',
                        'the licence in the SDK package', 'the editor on Windows', a.webview2_license))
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
