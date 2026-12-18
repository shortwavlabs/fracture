# P3: production pedal assets (private, built locally)

> **Since 2026-12-18 the runtime assets are public, in `assets/pedal`, with their source and tools documented in
> [ASSET-SOURCE.md](ASSET-SOURCE.md); statements below that the assets are private describe their state at P3.**
> **From candidate 0.4.1-p3-glb on (now 0.4.2-p3-glb) this file is superseded.** The editor no longer shows Cycles
> renders: it lights the PBR GLB in three.js. The asset, its pipeline and its checks are in
> the P3 GLB recovery record (private, not in this repository) (sections 2, 14 and 15); `FRACTURE_RUNTIME_ASSETS` now names the folder
> `p3_glb/reference_phaseD1/export` (0.4.1: `reference_phaseC/export`). What follows describes candidate 0.4.0-p3 and is kept as the record of that candidate: the GLB editor was approved on 2026-12-15 and the rendered-frame build tools this file names (`tools/assets/runtime_render.py`, `runtime_assemble.py`, `runtime_manifest.py`, `runtime_contract.py`) were then removed (last present at `a990c6d`).

The editor's pedal comes from the approved V03-final Blender master. The master and everything derived from it
(renders, runtime GLB) are private: they never enter Git, CI or any external service. The public build works without
them and draws a flat pedal (`docs/P3-INTEGRATION.md` §5).

This file records how the private assets are built and checked, so the same bytes can be rebuilt and audited. Paths are
given relative to the owner's Blender workspace, written `<BW>` (the folder holding `fracture/v03/`).

## Approach: rendered for the editor's camera

The editor's camera never moves: orthographic, straight down, the V03 front framing (140 mm square). So Cycles renders
what that camera sees, with the master's own scene, lights, materials and render settings, and the editor shows the
renders as rendered: no lighting and no tone mapping in the browser. Anything that changes is rendered in each state:

| Render | What it is | Editor |
|---|---|---|
| base | The whole frame in the default state, at 3920 px (28 px/mm), without the turning knobs and trims (they still cast shadows and reflect) and without the display text | Drawn first |
| patches | Each switch, button and LED group in each state (toggles OFF/ON; SEED and the preset buttons RELEASED/PRESSED; MODE pressed × 4 qualities; BYPASS pressed × ON/OFF), rendered as a region of the same frame with 2 mm of context, cut to its box, edge faded over 0.5 mm | The current state over the base |
| display | The dot grid with every dot lit | Lit cells of the 89 × 7 grid from the preset name; the base elsewhere |
| inserts | Each spun knob insert alone | Over its knob; does not turn (it looks the same at every angle) |
| frames | Each knob and trim alone, turned through one repeat of its flutes: knobs 8 lobes (45°) in 30 frames of 1.5°, trims 36 flutes (10°) in 8 frames of 1.25°; halved to 14 px/mm | The two frames either side of the knob's angle, each turned the rest of the way, blended |
| matcaps | A sphere of the pointer paint where each knob stands | Shades the turning pointer stripe and the trim's index (meshes) by their normal |

The knob frames repeat exactly because the knob rendered is a symmetric copy built from the lobes away from its pointer
(checked: every vertex outside the pointer's sector within 1 µm of the original's, no new open edges; the pointer is
drawn as a mesh) and because its wear pattern is pinned to the rest pose. The trims are already 36-fold symmetric.

An earlier route baked the master's materials to PBR textures and lit them in three.js with the studio environment.
Its metals, LEDs and trims did not look like the V03 renders, and the owner asked for maximum quality first; it was
replaced, and its scripts removed (Git history keeps them).

Consequences, also listed as limitations in `docs/P3-VERIFICATION.md`:

- The view cannot change (the editor never offers one).
- Knob wear and the inserts' spin marks stay where the rest pose has them while the knob turns; the pointer turns.
- The renders are filtered down to the window (28 px/mm base, 14 px/mm knobs); every size shows the same picture.
- Only the default state has a V03 reference render. The other states (other qualities, pressed buttons, bypass off,
  toggles on, knobs turned) are renders of the same master but were never compared with an approved image.

## Inputs

| Input | Identity |
|---|---|
| Master | `<BW>/fracture/v03/final/fracture_v03_final.blend`, sha256 `9391db3974dac08885eb88701b35069de87f9ccea39a32e4256dec3dcaf05a1d`; read only, never opened for writing |
| Control mapping | `docs/design/p2-mapping-v03.json` (byte-identical to the master's `mapping_v03.json`) |
| Layout | `docs/design/p3-layout.json` (numbers only: boxes, the display grid) |
| Blender | 5.2.1, background, `--factory-startup --disable-autoexec`, through the storage guard (`<BW>/fracture/v03/tools/blender_guarded.sh`); Cycles on the GPU (Metal) |
| Scripts | `tools/assets/runtime_render.py`, `runtime_assemble.py`, `runtime_contract.py`, `runtime_manifest.py` at the commit that built the assets |

## Steps

Each stage refuses to run on the master itself or to write beside it, and checks the master's hash before and after.
`OUT=<BW>/fracture/v03/p3_runtime`.

1. **Byte copy** of the master into `$OUT/work/master_copy.blend` (hash must equal the master's).
2. **Renders** (stage 1): `blender_guarded.sh $OUT/work/master_copy.blend --python-exit-code 1 --python
   tools/assets/runtime_render.py -- --master <master> --sha <sha> --design docs/design --out $OUT/lit/renders
   --outline-mm 0.24`. The master's render settings (Cycles, its samples, adaptive threshold and denoiser, Khronos PBR
   Neutral view at its exposure), transparent film, 8-bit sRGB PNG. The four mode-legend dash outlines are rebuilt at
   0.24 mm around their dash (the master's 0.12 mm misses 3:1 at the smaller windows; owner's instruction: widen
   minimally). Writes the PNGs and `renders.json` (settings, and per render its rectangle in mm, size and time).
   `--only` re-renders some kinds and keeps the others' records.
3. **Assembly** (stage 2): `blender_guarded.sh -t 1 $OUT/work/master_copy.blend --python-exit-code 1 --python
   tools/assets/runtime_assemble.py -- --master <master> --sha <sha> --renders $OUT/lit/renders --out
   $OUT/lit/export`. Keeps the master's hierarchy (PEDAL_ROOT, control, indicator and display nodes with their extras,
   hit proxies) and the knobs' painted marks; everything else becomes unlit quads carrying the renders (patches cut and
   faded, frames packed into one atlas per knob). Writes `fracture_runtime.glb`, `textures/` and `export_report.json`.
   The glTF exporter embeds the PNGs unchanged (checked byte for byte).
4. **Contract** (`runtime_contract.py --mapping docs/design/p2-mapping-v03.json --out <contract> --validate <glb>
   --validator <glb_validate.py> --report <result>`): the GLB against the mapping and the JUCE parameter contract,
   through guitar-gear-modeling's `glb_validate.py`. Every expected value comes from the mapping, never from the
   export.
5. **Build** the plug-in with the assets: `cmake -S . -B build -DFRACTURE_RUNTIME_ASSETS=$OUT/lit/export` then
   `cmake --build build`. The GLB is embedded in the plug-in binary (JUCE binary data); nothing is read from disk at run
   time. **A binary built this way contains the private assets: it is for the owner's audition only, never published
   or uploaded** (the public build and CI never see them).

## Manifest

`runtime_manifest.py --out $OUT/lit --master <master> --sha <sha> --contract <result>` writes
`$OUT/lit/export/asset_manifest.json`: every delivered file's sha256 and size (renders, GLB, textures), the master's
sha256 (re-hashed; it refuses if the master changed), the script commit and whether `tools/assets/` was clean,
Blender's version, the render settings, the stage reports and the contract result. A candidate built with assets cites
the manifest's sha256.

## Checks on the rendered editor

- `tools/assets/dash_contrast.py --boxes <final/work/dash_boxes.json> <snapshots>`: the mode-legend dash contrast on
  the editor harness's snapshots, by the V03-final QA method (criterion 3; it reproduces that QA's eight recorded values
  on `PLUGIN_FRONT_1440.png` and `PLUGIN_FRONT_720.png` exactly). Threshold 3:1, every dash, 4 sizes x ratios 2 and 1.
- `tools/assets/render_compare.py <PLUGIN_FRONT_1440.png> <editor_720_2x.png>...`: mean absolute error against the V03
  front render over the enclosure, and probe luminances. Guidance for the owner's comparison, not a criterion.

## Results

The run that built the candidate's assets (P3-VERIFICATION, Candidate). Blender 5.2.1, the master's render settings
(128 samples, adaptive threshold 0.01, OpenImageDenoise, Khronos PBR Neutral at −0.4 EV), 3920 px frame, outline
0.24 mm. The scripts are those of `b76102e`; the renders and the GLB were made from the same files just before that
commit (`asset_manifest.json` records the commit and that `tools/assets/` was clean when it was written).

| | |
|---|---|
| Renders | 318 in 47.7 min wall (render times: base 8.3 min, patches 6.3, frames 30.0, matcaps 2.5, inserts and display 0.5); 94 MB of PNG |
| Knob frames | 8 knobs x 30 (590 px, MIX and REVERB 410), 4 trims x 8 (250 px); symmetric copies within 0.0063 µm of the original away from the pointer; atlases at 14 px/mm (big knobs 1770 x 1475) |
| Patch seams | mean difference from the base at the patch edges 0.6 to 1.6 levels (of 255), per group |
| GLB | 42,394,824 bytes; 58 images, embedded byte for byte; 138 nodes; `KHR_materials_unlit` |
| Contract | `runtime_contract.py --validate`: pass |
| Against the V03 render | editor at 720 px ratio 2: mean absolute error 1.53 / 255 over the enclosure (P3-VERIFICATION) |
| Editor memory | one editor 751 MB in all, WebKit's GPU process 213 MB of it (P3-VERIFICATION, Limitations 7) |
