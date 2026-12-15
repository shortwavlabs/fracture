# P3 rendering architecture: the departure from the PBR GLB pipeline

**Status: open, for the owner's review after the audition.** Candidate 0.4.0-p3 is a valid audition candidate. The
audition evaluates how it works and looks. It does not approve this rendering architecture. No other implementation
or investigation has been started.

## 1. What was intended

The brief's workflow is Blender master → derived scene → production GLB → Three.js → JUCE WebView. It is the
workflow of an earlier Shortwav Labs pedal, the reference. The GLB carries geometry and baked PBR materials (base colour,
ORM, normals). Three.js shades them in real time, with lighting translated from the master's studio. Moving parts
are live geometry.

## 2. What was built first, and why it was rejected

Commits `86835e8` to `27e8cbb` built that pipeline:

- **Asset stages.** Byte copy of the master, then preparation (meshes only, `UV_BAKE` layers in three atlas families).
  Then a panel bake that baked the print and the paisley relief into the panel textures, with no coincident geometry.
  Then hardware and knob bakes with guitar-gear-materials' `pbr_bake.py`, the export, the contract check and the
  manifest. The GLB was about 55 MB.
- **Lighting** (`web/src/scene.js`, `STUDIO`), translated from the master:
  - its HDRI world and grey ground;
  - its four area lights, as cards in one PMREM environment captured 60 mm above the panel;
  - the key softbox as a spot light, because three.js's image-based anisotropy does not bend a reflection seen
    straight on;
  - Khronos PBR Neutral tone mapping at −0.4 EV.
- **Finishes the bakes could not carry:** glass LED lenses (transmission, IOR 1.52, the master's absorption) over an
  emissive die; a glass display window; circular brushing on the knob inserts and the footswitch cap.

**The owner's verdict:**
1. "the metal textures do not looks good".
2. Then, of the screenshots: "this does not look good at all".
3. Then: "it's not just the metal shades, it's also the led light, the trim pots, etc... none of it looks like the
   v3 renders".

**Measured at `27e8cbb`**, against `PLUGIN_FRONT_1440.png` over the pedal:
- mean absolute error 26.8 / 255;
- toggle bats 92 against 139.

The candidate scores 1.53 / 255 with the later `render_compare.py`. The two masks are not shown to be identical, so
treat the comparison as indicative.

**Causes diagnosed at the time.** These are from side-by-side crops against the V03 render; each one was not isolated
by an A/B experiment.

| Part | What was wrong | Cause |
|---|---|---|
| Nickel and chrome (nuts, washers, toggle bats, bezels) | Grey, dull; toggle bats dark | In Cycles these facets mirror the master's large softboxes. At run time the key softbox was a spot light, and one distant PMREM gave no local reflections (no probes), so the facets reflected a dim environment |
| Footswitch cap | Wrong finish | An implementation error: circular brushing was applied where the master has a polished cap with fine scratches |
| Hardware wear | Blotchy, grainy; a dotted ring around each toggle | Wear baked at a low sample count, visible at ratio 2 |
| Enclosure edge, jack nuts | Faint rectangles, dirty nuts | Hidden faces inside jack holes and bores shared atlas space with visible faces. The fix was written but never run |
| Knob skirts | Flat black | The master's warm sheen did not survive bake plus runtime lighting |
| LEDs | Unlike the V03 lenses | The glass-over-die translation did not reproduce the master's Cycles lens |
| Trim pots | Unlike V03, with a light ring | Part material translation. The ring was a page style meant for the output-trim box; it was fixed, and was not a pipeline fault |

**What they have in common.** The master's look comes from Cycles path tracing: large area lights, interreflection,
contact shadows, the denoiser and the view transform. A real-time PBR translation reaches it only after fitting it to
this master: lighting, local probes, per-finish anisotropy, LED glass and clean high-sample bakes. The reference
case studies (section 4) show that fitting took two Blender stages and several owner reviews. Here the owner asked for
"maximum quality first; we'll optimize later". The editor's camera is fixed and orthographic. So Cycles renders made
from that camera reproduce the master by construction, and that became the candidate.

## 3. What the candidate does instead

The chain is still Blender → GLB → Three.js → JUCE WebView, but the GLB carries Cycles output, not PBR materials
([P3-ASSETS.md](P3-ASSETS.md)):

- The base frame is rendered at 28 px/mm.
- Every changing state is a separate render: switches, buttons, LEDs, the display's lit dots, the spun inserts.
- Each knob and trim is a set of frames over one repeat of its flutes.
- These sit on unlit quads. Three.js only composites them, blends knob frames and draws the pointer marks. It does
  no lighting.

**Consequences:**
- One view only: no perspective, hero or rotating views.
- Wear and insert spin marks do not turn with a knob.
- The knob frames use a symmetric copy of each skirt with wear pinned. They match an independent Cycles render of
  the turned knob to 2.79 / 255 ([P3-VERIFICATION.md](P3-VERIFICATION.md)).
- Changed states have no V03 reference image.
- Any visual change needs a re-render, about 48 minutes on this machine.
- The GLB is 42.4 MB, embedded in the plug-in.
- An open editor costs 751 MB. This is not optimized yet, and it is not shown to be caused by the architecture.

## 4. FRACTURE and the reference pipeline compared

**Sources.** The reference column comes only from the public agent-skills references that record it as a case
study:
- `guitar-product-render/references/runtime-lighting-and-probes.md`;
- `guitar-gear-materials/references/runtime-wear-metal-and-led.md`;
- `guitar-gear-modeling/references/runtime-derivative-and-geometry-fidelity.md`;
- `juce-plugin/references/webview-gpu-memory-and-context-recovery.md`.

The reference project's scene code and Blender build scripts were not read. The reference column is therefore
REPORTED, not verified against its source.

| | Reference pedal (its accepted stage, per the case studies) | FRACTURE first attempt (`27e8cbb`, rejected) | FRACTURE candidate (`b76102e`) |
|---|---|---|---|
| Derived scene | Built from the master, which is never saved; derivative saved separately | Same principle: byte copy, master hash checked | Same |
| Geometry in the GLB | Full detail, no reduction (597,676 triangles; reduction to 249,168 was rejected in B2) | Full meshes per atlas family | Flat quads for renders, plus pointer-mark meshes and hit proxies |
| Surface data | Baked PBR (base colour, ORM, normals; 16 samples, no denoiser, AO per family), procedural wear transferred from the master | Baked PBR per family; panel print baked into the panel | Cycles beauty renders with the master's samples, denoiser and view transform |
| Lighting | Translated to its own master; PMREM studio, NeutralToneMapping; B2's copy of another product's rig was rejected | Translated to FRACTURE's master: HDRI, cards in one PMREM, spot key, PBR Neutral −0.4 EV | None at run time: lighting is in the renders |
| Local reflections | 10 probes of 128 px, captured from the scene at load (`PMREMGenerator.fromScene`) | None | In the renders (path traced) |
| Spun and turned metal | glTF anisotropy: the master's value × 0.35 (knob tops), × 0.6 (turned cap), patched after export | Circular tangents, anisotropy fitted (0.5 inserts, 0.27 cap) | Rendered; insert marks do not turn |
| LEDs | Master geometry (lens, die, cup); glass with transmission, IOR and volume; emissive die. B2's opaque dome was rejected ("a red circle painted on the pedal") | Glass with transmission over an emissive die | Rendered on and off states |
| Turning controls | Live meshes, shaded every frame | Live meshes | Frames over one flute period, blended; pointer mark live |
| Views | Camera presets shipped as data (a JSON file), no cameras in the GLB | One fixed orthographic view, shaded in real time | One fixed orthographic view, pre-rendered |
| Cost notes | Transmission glass about 77 MB of graphics memory; frames 1–5 ms on the tested GPU | GLB about 55 MB | GLB 42.4 MB; editor 751 MB (WebKit total) |
| How it reached acceptance | An earlier stage rejected by the owner; the accepted one recovered through scored A/B experiments against matched Cycles renders and owner review (MAE guided, the owner decided) | Rejected after one review | Owner audition pending |

The main difference, as far as these sources show: the reference kept real-time PBR and spent a whole stage fitting lighting,
probes, anisotropy and LED glass to its master under owner review. FRACTURE's first attempt stopped before that
fitting (no probes, low-sample bakes, an atlas defect, a wrong cap finish). The candidate then moved the lighting out
of the runtime altogether.

## 5. For the decision after the audition

No work has started on any of these:

1. **Keep the pre-rendered architecture.** Optimize memory, and decide whether turning wear and insert marks matter.
2. **Return to real-time PBR, fitted as the reference was:** high-sample bakes without the atlas defect, local probes,
   the master's finishes, LED glass tuned to the master, scored against matched Cycles renders.
3. **A hybrid:** the pre-rendered static pedal with live PBR for the moving parts only.

**Decided, 2026-12-15:** option 2. The pedal is a PBR GLB lit in real time (candidates 0.4.1-p3-glb and 0.4.2-p3-glb);
the owner auditioned and approved 0.4.2-p3-glb ([P3-GLB-AUDITION-CHECKLIST.md](P3-GLB-AUDITION-CHECKLIST.md)). The
pre-rendered architecture described above is superseded and its build tools were removed from the tree
(`tools/assets/runtime_render.py`, `runtime_assemble.py`, `runtime_manifest.py`, `runtime_contract.py`: last present
at `a990c6d`).
