# P3: production pedal assets (private, built locally)

The editor's 3D pedal comes from the approved V03-final Blender master. The master and everything derived from it
(prepared scene, baked textures, runtime GLB) are private: they never enter Git, CI or any external service. The public
build works without them and draws a flat pedal (`docs/P3-INTEGRATION.md` §5).

This file records how the private assets are built and checked, so the same bytes can be rebuilt and audited. Paths are
given relative to the owner's Blender workspace, written `<BW>` (the folder holding `fracture/v03/`).

## Inputs

| Input | Identity |
|---|---|
| Master | `<BW>/fracture/v03/final/fracture_v03_final.blend`, sha256 `9391db3974dac08885eb88701b35069de87f9ccea39a32e4256dec3dcaf05a1d`; read only, never opened for writing |
| Control mapping | `docs/design/p2-mapping-v03.json` (byte-identical to the master's `mapping_v03.json`) |
| Blender | 5.2.1, background, `--factory-startup --disable-autoexec`, run through the storage guard (`<BW>/fracture/v03/tools/blender_guarded.sh`) |
| Bake helper | guitar-gear-materials `pbr_bake.py` (agent-skills `68827dc3`) |
| Scripts | `tools/assets/runtime_*.py` at the commit that built the assets |

## Steps

Every stage refuses to run on the master itself and checks the master's hash at the end. `OUT=<BW>/fracture/v03/p3_runtime`.

1. **Byte copy** of the master into `$OUT/work/master_copy.blend` (hash must equal the master's).
2. **Prepare** (`runtime_prepare.py`, on the copy): meshes only, bake sources moved to `RT_BAKE_SOURCES`, unused parts
   removed, a `UV_BAKE` layer per baked part packed into three atlas families (PANEL, KNOBS, HARDWARE). Writes
   `$OUT/fracture_rt_prepared.blend`, `prepare_report.json`, `bake_families.json`.
3. **Panel bake** (`runtime_panel_bake.py`): the enclosure's top chart (2048²) and edge-on faces (1024²) in two passes
   per channel. The second pass bakes selected-to-active from the paisley relief and the printed legends, dashes and
   outlines, so the print is baked into the panel's textures with no coincident geometry (no z-fighting).
   Writes `panel_{top,side}_{base_color,orm,normal}.png` and `panel_bake.json` into `$OUT/textures`.
4. **Family bakes** (`pbr_bake.py --config bake_families.json --out $OUT/textures`): KNOBS and HARDWARE, object by object,
   with the bake sources removed from the scene first. Provenance in `bake_provenance.json`.
5. **Export** (`blender_guarded.sh -t 1 ... runtime_export.py -- --out $OUT/export --textures $OUT/textures`; one
   thread, because threaded tangents vary in their last digits between runs): one runtime material per family (base
   colour, ORM, normal on `UV_BAKE`), placeholder materials for the live parts (LEDs, display, hit proxies), extras
   kept. Writes `$OUT/export/fracture_runtime.glb` and `export_report.json`. Run twice: the repeat must be identical.
6. **Contract** (`runtime_contract.py --validate ... --report ... --compare <repeat>`): the GLB against the mapping and
   the JUCE parameter contract, through guitar-gear-modeling's `glb_validate.py`. Every expected value comes from the
   mapping, never from the export.
7. **Layout** (`runtime_layout.py`, read only): `docs/design/p3-layout.json` (committed: numbers only, no asset).
8. **Build** the plug-in with the assets: `cmake -S . -B build -DFRACTURE_RUNTIME_ASSETS=$OUT/export` then
   `cmake --build build`. The GLB is embedded in the plug-in binary (JUCE binary data); nothing is read from disk at
   run time.

## Manifest

`runtime_manifest.py --out $OUT --master <master> --sha <sha> --contract <report>` writes
`$OUT/export/asset_manifest.json`: each delivered file's sha256 and bytes, the master's sha256 (re-hashed; it refuses if
the master changed), the script commit and whether `tools/assets/` was clean, Blender's version, the bake settings and
the stage reports. A candidate built with assets cites the manifest's sha256.

## Checks on the rendered editor

`tools/assets/dash_contrast.py --boxes <final/work/dash_boxes.json> <snapshots>`: the mode-legend dash contrast on the
editor harness's snapshots, by the V03-final QA method (criterion 3; it reproduces that QA's eight recorded values on
`PLUGIN_FRONT_1440.png` and `PLUGIN_FRONT_720.png` exactly).

## Results

Pending: the bakes are running (panel at 16 samples, normal 64). Recorded here when they finish: bake times, texture
sizes and memory, GLB size, contract result, and the comparison with the V03 renders.
