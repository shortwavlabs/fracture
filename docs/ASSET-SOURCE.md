# The pedal artwork: editable source, regeneration and verification

The editor's 3D pedal is four files in [`assets/pedal`](../assets/pedal/README.md). This page says where their
editable source is, what it contains, how the runtime files are made from it, and what was checked for 1.0.0.

## Getting the source

The editable source is one Blender file, `fracture_pedal.blend`, in the archive **`FRACTURE-<version>-pedal-source.zip`
attached to each GitHub release** (<https://github.com/shortwavlabs/fracture/releases>). It is not in the repository:
39 MB of binary that changes rarely, which the owner preferred not to grow the repository's history with. The archive
is also the Corresponding Source of the artwork inside the plug-in binaries ([LICENSING.md](LICENSING.md)).

For 1.0.0 (the archive is deterministic: `tools/glb/make_source_archive.py` gives these bytes again from the same
Blender file):

| File | SHA-256 |
|---|---|
| `FRACTURE-1.0.0-pedal-source.zip` | `d7633dc452651e55a503ed98f3ce8b060a446ed764ed1ff9dbba2e5200c53276` |
| `fracture_pedal.blend` inside it | `7dbe04a9a9a63110448a6f7f1484280e8bcbccfd05a88fa23ab31c3e0a4aa5c0` (38,757,943 bytes) |

Check a download with `shasum -a 256 FRACTURE-1.0.0-pedal-source.zip`, then `shasum -a 256 -c SHA256SUMS` inside it.

## What the file is

A sanitized, self-contained copy of FRACTURE's approved Blender master (V03 final, approved 2026-12-14), made for
publication. It holds the whole pedal: geometry with its modifiers, procedural materials, the paisley and wear
generators, the control rig's empties and properties, the studio (lights, ground, cameras) and the render settings.

- **Self-contained:** no linked library, no external file, no script, no driver expression. Packed inside: the
  *Studio Small 09* HDRI (Poly Haven, CC0-1.0) and the Doto font (SIL OFL 1.1, the display's lettering; its licence
  text is in the archive). The printed legends use Blender's built-in font, which Blender provides
  ([LICENSING.md](LICENSING.md), item 4).
- **Opens on a clean install:** checked with Blender 5.2.1 started with factory settings and an empty user folder
  (`--factory-startup`, `BLENDER_USER_RESOURCES` pointing at an empty folder, scripts disabled): no missing file, no
  undefined node, only Blender's own add-ons, 181 evaluated meshes, and a Cycles render completes.
- **What was removed from the private master, and why:** the design library it was built from (component models
  outside the scene, other products' parts, their collections and asset marks, placeholders that instanced them),
  development notes and private file paths (text blocks, scene and object properties, the saved interface, weak
  library references), and names that used a third party's trade mark as a style name (the large knob is
  `GG_KNOB_LOBED_L_*`). Nothing that renders changed: materials, node values, transforms, modifiers and render
  settings compare equal to the master's, and the knob meshes' geometry is identical.

## Regenerating the runtime files

Requirements: Blender 5.2.1 (macOS, Windows or Linux; the bakes use Cycles on the GPU where Blender finds one, and
the CPU otherwise), Python 3, and for the last two stages Node.js with `web/`'s packages (`npm ci` in `web/`) and a
Chromium-based browser. Everything else is in [`tools/glb`](../tools/glb) at the release's tag.

1. **Bake and export** (about an hour on an Apple M5 Max GPU):

   ```bash
   tools/glb/regenerate.sh fracture_pedal.blend out
   ```

   In order: a byte copy of the source; `prepare.py` (a bake-ready derivative: modifiers applied, text and curves made
   meshes, cutters removed, one `UV_BAKE` atlas per material family; the bake configuration `bake.json`; the HDRI);
   `bake_configs.py` (the four targeted bakes below); `pbr_bake.py` for the seven families (base colour, ORM, normal;
   64 samples, 4096 px for paisley, enclosure, knobs, hardware, 2048 px for plastic, trims, spun caps); the spun caps
   again at 4096 px; the paisley plate's occlusion again with the enclosure, the print and the hit proxies hidden;
   longer-ray occlusion for hardware, plastic and enclosure, merged into their ORM maps (`merge_ao.py`);
   `repair_bake_rows.py` on the paisley maps; `export.py` (the GLB, with the toggles' bushings, threads and washers
   repaired); `bake_ground_ao.py` for `ground_ao.png` and `plate_light.png`.
2. **Optimize** ([`optimize_fracture.sh`](../tools/glb/optimize_fracture.sh), its header lists the four steps): the
   paisley relief's normal map baked in the browser (`tools/glb/harness`, `?bakeNormal=GG_PEDAL_PaisleyTop`), the
   relief plate flattened onto it, the maps re-encoded as WebP by the browser (`encodeTextures`), meshes simplified
   and deduplicated (`optimize.mjs`).
3. **Resize the maps** to the approved sizes:
   `python3 tools/glb/resize_maps.py in.glb fracture_pbr_opt.glb SPUN_=1024 PAISLEY_=2048 TRIMS_=1024 PLASTIC_=1024 HARDWARE_=2048 KNOBS_=2048 ENCLOSURE_normal=2048`.

The shipped files are the approved ones, not a regeneration: a regenerated file is a new candidate, and it would
need its own visual acceptance before replacing them.

## Reproducibility, established for 1.0.0

A complete regeneration from this source with `tools/glb/regenerate.sh` is being run for 1.0.0; its comparison with
the approved intermediate files is recorded here when it ends.

## Verification of the shipped runtime files

The shipped GLB (`329d15cd…`) against the approved 0.5.0-p4 GLB (`32d7539b…`), 2026-12-18. Evidence kept privately
with the owner's records; the checks are reproducible with the repository's own tools and the editor harness
(`tests/editor_harness.mm`).

**Structure.** The binary chunk (every vertex, index and texture) is byte-identical (sha256 `6d2c18f7…c138`).
JSON values: 32 removed (the scene's development properties: parameter histories, wear-pass versions, a manufacturing
review, asset lists and a template note; three toggles' superseded animation-axis notes), 17 changed (the root's
mapping reference, now `docs/design/p2-mapping-v03.json`, byte-identical to the file it named; sixteen mesh names
`GG_KNOB_MOOG_L_*` → `GG_KNOB_LOBED_L_*`), none added. Nodes, hierarchy, transforms, materials, textures and
accessors are otherwise equal. The guitar-gear-modeling skill's `glb_validate.py --compare` agrees: differences in the
`meshes`, `nodes` and `scenes` JSON sections only, none in any buffer view. The editor finds nodes by name; no node
was renamed, and no page code refers to the mesh names.

**Contents audit.** Every string in the JSON: no private path, no other product, no third-party trade mark. Embedded
images: PNG with only `IHDR`, `pHYs`, image data; WebP with a standard sRGB colour profile. `plate_light.png` and
`ground_ao.png`: standard colour chunks and a 72-dpi resolution tag, no text. The HDRI's header: format and size only.
No readable text in the binary data outside the images.

**Rendering and interaction, macOS WKWebView** (the production page of 0.5.0-p4, unchanged; harness built with the
files of `assets/pedal`). One capture set is 244 images and 21 logs: the default view at four sizes and two pixel
ratios with 3×3 macro tiles, the preset-name sequence, controls moved, the three quality modes (LEDs, display), the
four camera views, four free-rotation stations, camera reset, gestures, view jumps, a hit-test sweep, 100 synthesized
drags over 20 controls in 5 poses, real pointer drags, the preset footer, a pacing benchmark and a 20-second memory
series. Sets were taken with the approved GLB (twice, for the noise floor), the metadata-only GLB and the shipped GLB.

| Comparison | Result |
|---|---|
| Captures, approved vs shipped | 224 of 244 byte-identical; the other 20 (the preset-name sequence at 720 px) have identical decoded image data and differ only in the display colour profile the screenshot embeds. The preset-footer captures equal the approved asset's when both start from an empty preset store (the scenario otherwise reuses presets saved by an earlier run) |
| Interaction logs | identical text: hit tests (99 of 100 drags hit their own control in every set; the exception, `preset_next` hidden behind a knob in one rotated pose, is in the approved P4.3 evidence too), drags, camera, presets |
| Approved captures vs the P4.2 qualification evidence | byte-identical (the same views and stations): the comparison is tied to the existing oracle, and no new reference was made |
| Size and memory | GLB 38,245,068 bytes (−8,044); after load 185 geometries, 88 textures, 41 programs in every set; WebKit peak 2,537 MB and 2,305 MB settled (approved: 2,538 and 2,307); pacing 59–60 frames/s, no frame while idle |

Not covered here: Windows (WebView2) and Linux (WebKitGTK) rendering of the asset beyond CI's page test (the pedal's
first frame revealed), and a DAW: the release candidate's own gates (`ops/gates.json`).
