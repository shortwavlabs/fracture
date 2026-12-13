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

JUCE vendors further libraries (zlib, HarfBuzz, libpng and others), inventoried in
`third_party/JUCE/JUCE.spdx.json`. Upstream file headers spell the name "Emilie Gillet"
and are kept exactly as published. Before any binary is distributed (release gate P4),
this list must be derived from what the build actually links, with the licence texts
included in the package.

"Mutable Instruments" is a registered trademark of its owner. FRACTURE is an
independent adaptation. It is not affiliated with or endorsed by Mutable Instruments
or Émilie Gillet, and it does not use the module's name as product branding.
