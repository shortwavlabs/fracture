# FRACTURE pedal: runtime assets

The four files the production editor embeds (JUCE binary data, byte for byte; `web/build.mjs`, `CMakeLists.txt`).
A normal build uses this folder (`FRACTURE_RUNTIME_ASSETS`, default `assets/pedal`); CMake refuses any file whose
SHA-256 differs from [`packaging/production-assets.sha256`](../../packaging/production-assets.sha256), and
`-DFRACTURE_FLAT_EDITOR=ON` builds the flat editor without them (a diagnostic and recovery fallback).

| File | Bytes | SHA-256 | Role |
|---|---|---|---|
| `fracture_pbr_opt.glb` | 38,245,068 | `329d15cdb05e1556c01b1cacae5a76567c57f62a49288d7f80e6676773abc5d9` | the pedal: geometry, PBR materials, 21 embedded textures, the control rig |
| `studio_small_09_2k.hdr` | 6,312,947 | `36724313c0fc66dab126ff90f081b85a0b1ef47be65eda1417bd20b033f0573f` | image-based lighting |
| `plate_light.png` | 933,527 | `84e6eda9ef1f05377a9f68cee98b0ee1279841c786b029c1a393e071e03add50` | the control plate's baked light |
| `ground_ao.png` | 825,032 | `a73df54a1adc80b7f9026df33f9632d8a32e390933c4eaa08b0f73e8a3e5e7ac` | the studio ground's baked occlusion |

**What these bytes are.** The HDRI and the two light maps are the files of the approved candidates 0.4.2-p3-glb and
0.5.0-p4, unchanged. The GLB is that approved GLB (`32d7539b…47e5`) with text-only changes in its JSON part, made for
publication with the owner's approval (2026-12-18): development notes and private file references removed from the
node properties (32 values), the root's reference to the control mapping pointed at this repository's
`docs/design/p2-mapping-v03.json` (byte-identical to the mapping it named before), and sixteen knob mesh names made
neutral (`GG_KNOB_LOBED_L_Body`, `…_Insert`, instead of a third party's trade mark used as a style name). Its binary
part, which holds every vertex, index and texture, is byte-identical to the approved file's. The editor's captures in
the macOS WebView with these files have the same image data as the captures with the approved ones, in every view,
state and interaction the qualification covers (224 of 244 files byte-identical; the other 20 differ only in the
colour profile the screenshot embeds) ([docs/ASSET-SOURCE.md](../../docs/ASSET-SOURCE.md), Verification). The
files are never regenerated, re-encoded or optimized in place: a changed asset is a new file with a new hash and a new
approval.

## Provenance and licences

| File | Author and copyright | Licence |
|---|---|---|
| `fracture_pbr_opt.glb`, `plate_light.png`, `ground_ao.png` | Shortwav Labs, 2026 | AGPL-3.0-only ([LICENSE](../../LICENSE)) |
| `studio_small_09_2k.hdr` | *Studio Small 09* by Sergej Majboroda, [Poly Haven](https://polyhaven.com/a/studio_small_09), unmodified: its size and MD5 equal Poly Haven's published 2k file (checked against its API, 2026-12-17) | CC0-1.0 |

**How the Shortwav Labs files were made.** From FRACTURE's Blender master (V03 final, approved 2026-12-14), by the
scripts in [`tools/glb`](../../tools/glb): a derived scene (`prepare.py`), PBR texture bakes per material family
(base colour, ORM, normal; `pbr_bake.py`), `export.py` to glTF, the light and occlusion bakes (`bake_ground_ao.py`),
the optimization (`optimize_fracture.sh`) and the texture resizing that gave the approved maps (`resize_maps.py`).
The master is original Shortwav Labs work. Its materials are procedural: the model contains no third-party image,
texture or model. The printed legends are geometry made with Blender's built-in text font
([docs/LICENSING.md](../../docs/LICENSING.md), item 4); the display font, Doto (SIL OFL 1.1, `web/fonts`), is not in
the GLB.

**The editable source.** The GLB is a derived, optimized form; the preferred form for modifying the artwork is the
Blender file, a sanitized, self-contained copy of the master. It is attached to each GitHub release as
`FRACTURE-<version>-pedal-source.zip`; [docs/ASSET-SOURCE.md](../../docs/ASSET-SOURCE.md) gives its hash, its
contents, the Blender version and the commands that regenerate these files from it.

**Branding.** These files show the FRACTURE wordmark and no Shortwav Labs symbol. The Shortwav Labs name and symbol
are reserved separately ([BRANDING.md](../../BRANDING.md)).
