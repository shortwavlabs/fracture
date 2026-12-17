# FRACTURE pedal: runtime assets

The four files the production editor embeds (JUCE binary data, byte for byte; `web/build.mjs`, `CMakeLists.txt`).
A normal build uses this folder (`FRACTURE_RUNTIME_ASSETS`, default `assets/pedal`); CMake refuses any file whose
SHA-256 differs from [`packaging/production-assets.sha256`](../../packaging/production-assets.sha256), and
`-DFRACTURE_FLAT_EDITOR=ON` builds the flat editor without them (a diagnostic and recovery fallback).

**Status (2026-12-17): the files are not yet in the repository.** They are added unchanged, at the hashes below, once
the owner has confirmed the provenance review (P5, [docs/RELEASE.md](../../docs/RELEASE.md#production-assets)).

| File | Bytes | SHA-256 | Role |
|---|---|---|---|
| `fracture_pbr_opt.glb` | 38,253,112 | `32d7539b3b7054c227d1503c42e63cfeca28fdff4460a723735f5102027f47e5` | the pedal: geometry, PBR materials, 21 embedded textures, the control rig |
| `studio_small_09_2k.hdr` | 6,312,947 | `36724313c0fc66dab126ff90f081b85a0b1ef47be65eda1417bd20b033f0573f` | image-based lighting |
| `plate_light.png` | 933,527 | `84e6eda9ef1f05377a9f68cee98b0ee1279841c786b029c1a393e071e03add50` | the control plate's baked light |
| `ground_ao.png` | 825,032 | `a73df54a1adc80b7f9026df33f9632d8a32e390933c4eaa08b0f73e8a3e5e7ac` | the studio ground's baked occlusion |

These are the bytes of candidates 0.4.2-p3-glb and 0.5.0-p4, which the owner approved; they are never regenerated,
re-encoded or optimized in place. A changed asset is a new file with a new hash and a new approval.

## Provenance and licences

| File | Author and copyright | Licence |
|---|---|---|
| `fracture_pbr_opt.glb`, `plate_light.png`, `ground_ao.png` | Shortwav Labs, 2026 | AGPL-3.0-only ([LICENSE](../../LICENSE)) |
| `studio_small_09_2k.hdr` | *Studio Small 09* by Sergej Majboroda, [Poly Haven](https://polyhaven.com/a/studio_small_09), unmodified: its size and MD5 equal Poly Haven's published 2k file (checked against its API, 2026-12-17) | CC0-1.0 |

**How the Shortwav Labs files were made.** From FRACTURE's Blender master (V03 final, approved 2026-12-14), by the
scripts in [`tools/glb`](../../tools/glb): a derived scene (`prepare.py`), PBR texture bakes per material family
(base colour, ORM, normal), `export.py` to glTF, the light and occlusion bakes (`bake_ground_ao.py`,
`cycles_light_split.py`), and the texture resizing that gave the approved V4 maps (`resize_maps.py`). The master is
original Shortwav Labs work, built on Shortwav Labs' own earlier pedal designs (enclosure, knob, footswitch, jack,
LED and toggle components, and its wear and paisley generators). Its materials are procedural: the model contains no
third-party image, texture or model. The printed legends are geometry made from Blender's built-in text font; the
display font, Doto (SIL OFL 1.1, `web/fonts`), is not in the GLB.

**Relation to the editable source.** The GLB is a derived, optimized form; the preferred form for modifying the
artwork is the Blender master. A self-contained, sanitized copy of the master is under the owner's review; it is
published with the source when approved. Regenerating the maps also needs the texture-bake script of the
guitar-gear-materials skill, whose redistribution terms are to be settled (docs/LICENSING.md).

**Branding.** These files show the FRACTURE wordmark and no Shortwav Labs symbol. The Shortwav Labs name and symbol
are reserved separately ([BRANDING.md](../../BRANDING.md)).
