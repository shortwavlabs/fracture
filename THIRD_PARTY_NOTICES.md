# Third-party notices

FRACTURE's own code is not yet licensed: the proposed outbound licence (AGPL-3.0-only)
awaits the owner's confirmation ([docs/LICENSING.md](docs/LICENSING.md)). The
components below keep their own licences.

| Component | Version | Licence | Where | Notice |
|---|---|---|---|---|
| Beads DSP, by Émilie Gillet | eurorack `f4cfa769` | MIT | `third_party/eurorack/beads/` (byte-identical); adapted in `src/engine/pot_laws.h` and `src/engine/engine.cpp` | In each file. The adaptations also credit Frédéric Meslin and Oliver Rockstedt, co-authors of `beads.cc` |
| stmlib, by Émilie Gillet | `e3bd7c9c` | MIT | `third_party/eurorack/stmlib/`; modified `random.h`/`random.cc` in `src/engine/overlay/` | In each file and in `third_party/eurorack/stmlib/LICENSE` |
| JUCE | 9.0.3 (`be29c814`) | AGPL-3.0-only or commercial; FRACTURE uses the AGPL path | `third_party/JUCE` (submodule) | `third_party/JUCE/LICENSE.md` |
| VST3 SDK (bundled with JUCE) | 3.8.0 | MIT | compiled into the VST3 | inventoried in `third_party/JUCE/JUCE.spdx.json` |
| AudioUnitSDK (bundled with JUCE) | 1.1.0 | Apache-2.0 | compiled into the AU | inventoried in `third_party/JUCE/JUCE.spdx.json` |
| Libraries JUCE vendors and compiles: zlib 1.3.2 (Zlib), HarfBuzz 14.2.1 (MIT-Modern-Variant), SheenBidi 2.9.0 (Apache-2.0), LunaSVG 3.5.0 and PlutoVG 1.3.2 (MIT), libpng 1.6.58 (libpng-2.0), libjpeg 10.0 (IJG), libwebp 1.6.0, FLAC 1.5.0, libogg 1.3.6, libvorbis 1.3.7, Opus 1.6.1, opusfile (BSD-3-Clause) | as listed | as listed | compiled into the plug-in (listed even where the linker may strip them) | each library's licence file in `third_party/JUCE/modules/…`; `JUCE.spdx.json` |
| Microsoft WebView2 SDK (loader, statically linked) | 1.0.3485.44 | Microsoft's licence in the NuGet package | the Windows VST3 | the package's licence file, copied into the Windows package |
| three.js | 0.187.0 | MIT | bundled into the editor page | `web/node_modules/three/LICENSE` (npm, pinned by `web/package-lock.json`) |
| Doto typeface | `web/fonts/Doto-Medium.ttf` | OFL-1.1 | the editor page's display font | `web/fonts/Doto-OFL.txt` |
| *Studio Small 09* HDRI by Sergej Majboroda, Poly Haven | `studio_small_09_2k.hdr` | CC0-1.0 | the 3D pedal's lighting (production build only; not in this repository) | none required |

Every package carries `THIRD-PARTY-NOTICES.txt` with all of these licence texts, assembled from the pinned
sources by `packaging/assemble-notices.py` (docs/RELEASE.md). Upstream file headers spell the
name "Emilie Gillet" and are kept exactly as published. The pedal's GLB and light maps are
Shortwav Labs' own work, not third-party; their licence is the owner's decision
([LICENSING.md](docs/LICENSING.md), P5 review).

"Mutable Instruments" is a registered trademark of its owner. FRACTURE is an
independent adaptation. It is not affiliated with or endorsed by Mutable Instruments
or Émilie Gillet, and it does not use the module's name as product branding.
