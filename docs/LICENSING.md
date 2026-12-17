# Licensing and provenance

**Status (2026-12-17): FRACTURE's own code is licensed under the GNU Affero General Public License, version 3 only
(AGPL-3.0-only),** the owner's decision for the first public release (1.0.0). The full text is in
[LICENSE](../LICENSE) (the FSF's `agpl-3.0.txt`); FRACTURE's own source files carry
`SPDX-License-Identifier: AGPL-3.0-only`. FRACTURE is free software with no activation, licence key, account, DRM,
network service or feature restriction; none exists in the code.

This is an engineering record of licences and obligations, not legal advice. Points that are interpretations rather
than settled facts are marked **open** below.

## What each part is licensed under

| Part | Licence | Where |
|---|---|---|
| FRACTURE's own code: `src/plugin`, `src/engine` (except the overlay's upstream files), `web/`, `tests/`, `tools/`, `scripts/`, `packaging/`, `CMakeLists.txt`, the workflows | AGPL-3.0-only | SPDX identifiers in the source files; [LICENSE](../LICENSE) for every file without one |
| FRACTURE's pedal artwork: `assets/pedal` GLB and light maps, and the editable Blender source once published | AGPL-3.0-only (owner's decision) | [assets/pedal/README.md](../assets/pedal/README.md) |
| Beads DSP and stmlib by Émilie Gillet (`third_party/eurorack`, byte-identical) | MIT, upstream notices unchanged | each file; [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) |
| FRACTURE's adaptations of upstream code: `src/engine/engine.cpp`, `src/engine/pot_laws.h` | `AGPL-3.0-only AND MIT`: the adapted upstream code keeps its MIT notice, verbatim | the file headers |
| The overlay: upstream Beads and stmlib files with narrow FRACTURE patches (`src/engine/overlay`, listed in [UPSTREAM-MODIFICATIONS.md](UPSTREAM-MODIFICATIONS.md)) | upstream MIT notice unchanged; see **open 1** | each file |
| JUCE 9.0.3 (`third_party/JUCE`, commit `be29c814`) and the libraries it vendors | JUCE under its AGPLv3 option (not its EULA); vendored libraries under their own licences | [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) |
| three.js 0.187.0, Doto font, Poly Haven HDRI, WebView2 SDK | MIT; OFL-1.1; CC0-1.0; BSD-3-Clause | [THIRD_PARTY_NOTICES.md](../THIRD_PARTY_NOTICES.md) |
| The Shortwav Labs name and symbol | trademarks, reserved separately | [BRANDING.md](../BRANDING.md) |

**Compatibility.** MIT, BSD-3-Clause, Zlib, IJG, libpng, ISC and CC0 terms permit combination with an AGPLv3 work
when their notices are kept; the Apache License 2.0 (AudioUnitSDK, SheenBidi) is compatible with the GPLv3 family in
that direction (the FSF's published position); the OFL allows bundling a font with software if the font keeps its
licence and is not sold by itself. JUCE requires an AGPLv3 work to be distributed under the AGPLv3 with its
corresponding source, which this choice satisfies. Every package carries `LICENSE` and `THIRD-PARTY-NOTICES.txt`
with every licence text (`packaging/assemble-notices.py`).

The Shortwav Labs name and symbol are not licensed by the AGPL or any other licence here: the copyright licence of
the files that contain the symbol (`web/assets/shortwav-labs-logo.svg`, `packaging/macos/Resources`) grants no
trademark right to suggest that a work comes from or is endorsed by Shortwav Labs. "Mutable Instruments" is a
trademark of its owner; FRACTURE is an independent adaptation, not affiliated with or endorsed by it.

## Corresponding source, per distributed artifact

| Artifact | Corresponding source |
|---|---|
| macOS AU and VST3, Windows VST3, Linux VST3 (all built the same way) | The tagged commit (`v<version>`): FRACTURE's source; `third_party/JUCE` (submodule, public); `third_party/eurorack` (vendored); `web/` with `web/package-lock.json` (three.js and esbuild from npm by exact version and integrity hash); `assets/pedal`; `CMakeLists.txt`, `packaging/`, `.github/workflows/` (the build and packaging scripts) |
| The pedal GLB and light maps inside those binaries | The files themselves in `assets/pedal`, plus the editable Blender master and `tools/glb` as their preferred form for modification: see **open 3** and **open 4** |
| Windows: the statically linked WebView2 loader | Microsoft distributes it as a binary library under BSD-3-Clause: see **open 2** |

Every package's `THIRD-PARTY-NOTICES.txt` names the source repository and the release's tag.

## Open questions, for the owner

1. **The overlay patches.** The overlay files are upstream MIT files with small FRACTURE patches, distributed as part
   of the AGPL program; their MIT notices are kept and no SPDX line is added, so that no file states a single licence
   where two apply. Offering those patches under MIT, like the files they change, would make each file
   single-licensed: the owner's choice.
2. **The WebView2 loader on Windows.** JUCE links Microsoft's `WebView2LoaderStatic.lib` (BSD-3-Clause, binary only)
   into the Windows plug-in. The AGPLv3 asks for the source of everything in the work except System Libraries;
   whether the loader counts as part of the platform's WebView2 component is an interpretation, not settled. If the
   owner wants certainty: ask counsel, or ask JUCE how it treats AGPL works that use WebView2.
3. **The editable source of the pedal.** The optimized GLB is plausibly not the preferred form for modifying the
   artwork; the Blender master is. A sanitized, self-contained copy is held for the owner's review and is published
   with the source once approved; the owner treats that approval as a prerequisite to distributing binaries.
4. **The bake script.** Regenerating the GLB's maps uses the texture-bake script of the guitar-gear-materials skill,
   whose repository has no licence file: its redistribution terms need settling (or the script a compatible licence)
   for the regeneration path to be complete.
5. **Legend glyphs.** The pedal's printed legends are geometry made from Blender's built-in text font, which ships
   in Blender without a notice of its own. Font licences ordinarily do not restrict artwork made with a font; that
   is an interpretation.

## Upstream terms kept (unchanged from P0)

- Beads (eurorack `f4cfa769`) and stmlib (`e3bd7c9c`) are MIT: every original notice is preserved, including the
  credit to Émilie Gillet and, in `beads.cc`'s adaptations, Frédéric Meslin and Oliver Rockstedt. MIT portions remain
  MIT and are not relabelled as Shortwav Labs code. Only the DSP and its dependency closure are vendored: no
  hardware design, firmware binaries, bootloaders, samples or trademarks.
- FRACTURE uses its own visual identity, not the Mutable Instruments name or logo nor the module's name. Factual
  credit appears in documentation and notices; no endorsement is implied.
- Not in the repository: private project code, third-party product artwork, proprietary impulse responses, paid
  assets, guitar recordings without permission, secrets, or private agent transcripts. Tests use self-generated
  stimuli.
