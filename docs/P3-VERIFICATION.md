# P3 verification report (candidate 0.4.0-p3)

> **From candidate 0.4.1-p3-glb on (now 0.4.2-p3-glb) the pedal is no longer rendered frames.** It is the PBR GLB lit
> in three.js: the P3 GLB recovery record (private, not in this repository) section 15 has the integration and its results. This file
> still describes candidate 0.4.0-p3 and is kept as the record of that candidate (the GLB editor was approved on 2026-12-15, and the rendered-frame build tools were then removed: last present at `a990c6d`); everything outside the pedal's
> drawing (bridge, parameters, presets, state, chrome, lifecycle) is unchanged.

What was verified for the P3 production editor, on what, and by which kind of check. Design and decisions are in
[P3-INTEGRATION.md](P3-INTEGRATION.md); asset provenance in [P3-ASSETS.md](P3-ASSETS.md); what only the owner can
judge in [P3-AUDITION-CHECKLIST.md](P3-AUDITION-CHECKLIST.md).

**Status: at the owner's acceptance gate.** The candidate AU is installed for the owner's audition on 2026-12-15 (owner's instruction); nothing merged or published. The
approved 0.3.1-presets AU is preserved byte for byte in `auditions/p1-presets-r2-candidate-20261213/` (rollback in the
checklist).

## Levels of verification

Every result below names its level. They are not interchangeable.

| Level | What runs | What it can show | What it cannot |
|---|---|---|---|
| **Engineering editor** | the native JUCE editor (`FractureEditor`), kept for diagnostics (`FRACTURE_NATIVE_EDITOR=1`, or no WebView backend) | the processor's parameters, presets and state work without the web page | anything about the production editor |
| **Test harness** | the processor and the web editor in test executables: `fracture_plugin_tests` (headless, all platforms) and `fracture_editor_harness` (real windows and real WKWebViews, macOS) | the bridge, state, presets, page start, real-time safety, rendering, memory, teardown, under scripted conditions | a host's threading, its windows, its automation and its preset menus |
| **Production editor** | the plug-in bundle as built (AU, VST3) loaded by a validator (pluginval, auval), which opens its editor | the shipped binary loads, passes the format's checks, opens and closes its editor | how it looks and handles; a DAW's behaviour |
| **Real DAW** | the candidate in Logic Pro | everything a user meets | **not done: the owner's audition** |

## Candidate

| | |
|---|---|
| Version | 0.4.0-p3 (AU version 0x400), class **audition**: for the owner's audition only, never to be published |
| Source | `b76102e`, clean tracked tree; built 2026-12-15T03:56Z (UTC), macOS arm64, Release |
| Bundles | `auditions/p3-candidate-20261214/` (local, outside Git): `AU/FRACTURE.component`, `VST3/FRACTURE.vst3` |
| AU | binary sha256 `321f68b9e8dc528d2e8093b3c90c48463fb7d3d884fb5fb097ae21685ca1870e`; tree `4228c037846b…` (`ops/releases/0.4.0-p3/au.tree.txt`) |
| VST3 | binary sha256 `8b968fd36003be8aead9739d933fe120467295ca0458766e95d52d09f3e4ff1b`; tree `d464fc856b64…` |
| Private assets | embedded in both: GLB sha256 `d5df43aa831a…` (42,394,824 bytes); private asset manifest sha256 `7dfbf48632b6…` ([P3-ASSETS.md](P3-ASSETS.md)) |
| Release record | `ops/releases/0.4.0-p3/manifest.json` (class audition; sha256 `743d88b1fa49…`) |
| Install and rollback | [P3-AUDITION-CHECKLIST.md](P3-AUDITION-CHECKLIST.md). Before the install the installed AU was 0.3.1 (tree `2b7b2ae81538…`), identical to the preserved copy (`diff -r`). Installed 2026-12-15: AU only (Logic does not use the VST3). The installed bundle's tree listing equals `au.tree.txt` (tree `4228c037846b…`) and its binary equals the manifest's `au` subject (`321f68b9…`) |

## Results

### DSP and the musical reference (test harness)

- The engine's only change is two host-rate gains for calibration and output trim, each exactly 1 at the defaults
  (+12 dBu, OUT 0.0 dB), where the signal is unchanged (`git diff main -- src/engine`: `GainRamp`, `input_gain`,
  `output_gain`, the input peak for the meter). No other DSP change.
- `p0_reference` (ctest) renders the preserved P0 baseline cases and requires them bit-identical: pass on the
  candidate's commit (below). The baseline itself was read, never rebuilt or overwritten.
- `engine_tests` (ctest): the 50 ms gain ramp (monotonic, exact at rest and at its target); calibration applied at the
  input (renders identical to a pre-scaled input); bypass the raw delayed input with calibration and trim set; trim
  +6 dB measured +6 dB; output finite and bounded while calibration changes. That both gains at 1 leave the signal
  unchanged is `p0_reference`'s check (above). `fracture_plugin_tests`: both gains exactly 1 by
  default, calibration not a parameter, snapped to 0.5 dB and clamped to −10…+24, the law (input × g, output trim / g),
  saved with the session and absent from old states (the defaults then), never touched by a factory preset.

### Engineering editor (test harness, headless)

- `fracture_plugin_tests`, "preset selector (native engineering editor)": the native editor opens on the processor,
  lists and selects the factory presets.

### Production web editor in a real WKWebView (test harness, macOS)

All on `b76102e` built with the private assets, harness `fracture_editor_harness`, macOS arm64. The screen was
locked during these runs: macOS then reports every window as covered and WebKit stops animation frames, so the page's
on-demand drawing stalls after its first frame (the first ratio-2 shots showed a blank display for that reason). The
harness now switches off WebKit's window occlusion detection (test-only SPI) and prints the page's visibility: every
run below reports `page visible`.

- **Start.** The page starts in 3D at 620, 720, 840 and 980 px, ratios 2 and 1 (WebKit's own 1x rendering).
- **Against the V03 render** (`render_compare.py`: the 720 px ratio-2 snapshot and `PLUGIN_FRONT_1440.png`, same
  camera, same pixel grid): mean absolute error 1.53 / 255 over the enclosure. Probes (editor / render): knob inserts
  200/195, 158/154, 124/122, 228/225, 177/173, 134/132, 245/244, 227/218; footswitch cap 105/105; toggle bat 133/138.
  Side-by-side crops (knob and trim, MODE and legends, bypass LED and footswitch, toggles): panel, print, LEDs,
  footswitch, toggles, knob skirts and trims match; the trim index reads about 1 px narrower.
- **Spun inserts: a visible difference, for the owner.** The editor shows the inserts' spin rings sharply. The V03
  1440 px render shows them almost smoothed away and the V03 2000 px front render shows them softer. The rings are
  the master's material, not an editor artefact: the editor's insert differs by 0.31 / 255 from the 28 px/mm Cycles
  render area-resampled to the editor's grid, and that resampled render still differs by 6.95 / 255 from the 1440 px
  render. Resolution alone does not explain it; that the denoiser smooths the rings at the coarser render resolution
  is an inference, not tested. No moiré at 620 and 720 px ratio 1.
- **Turned knobs against an independent render.** Cycles rendered the original DENSITY knob (not the symmetric copy,
  wear not pinned, pointer as modelled) at rest and at rest + 17° (between two frames); the editor was set to the same
  values (`--set density=0.843333`). Mean difference over the knob disc, 1440 px grid: 2.03 / 255 at rest, 2.79 at
  +17° (pointer sector 2.98, the rest 2.77); the same comparison with the knob left at rest gives 11.70, so the check
  separates a correct turn from a wrong one. Across a frame boundary (θ 16.49° and 16.51°) the knob disc changes by
  0.04 / 255 on average; the single larger pixel is the pointer mark's edge.
- **Dash contrast** (`dash_contrast.py`, criterion 3): every mode-legend dash at every size and ratio, lowest 5.68:1
  (VINTAGE, 840 px ratio 1); threshold 3:1: pass.
- **States** (`--set`): knobs and trims away from rest (DENSITY at 0.37, between two frames), AUTO GAIN and FREEZE on,
  MODE Clean Tape (orange LED, header text), bypass on (LED unlit): each shows its rendered state. These states have no
  V03 reference image.
- **Display** (`--names`): the 10 factory names at every size and ratio, lit on the rendered dot grid.
- **Memory** (`tests/webkit_footprint.sh`, sampled 12 s after opening): one editor 751 MB in all (harness 65,
  WebContent 468, GPU 213, Networking 5); two editors 1362 MB. No WebKit helper outlives the harness.
- **Open and close** (`--cycles 10`): the page starts in 0.72 to 0.79 s; the harness footprint after each close goes
  from 65.0 to 72.7 MB over the ten cycles.
- **Deleted preset, deterministic** (`--doomed`, P3-INTEGRATION §8): run on `00e458e`. The preset menu, bridge,
  controls, plug-in and engine sources are identical in `b76102e` (`git diff 00e458e b76102e -- web/src/chrome.js
  web/src/bridge.js web/src/controls.js web/index.html src/plugin src/engine` is empty). Not re-run on the candidate
  commit: it drives WebKit's native pop-up menu, which cannot be operated while the screen is locked.
- **Real-time safety:** `fracture_plugin_tests` (in ctest, 5 of 5 on this build: `docs/evidence/ctest-p3.txt`), 0
  allocations on the audio thread with the web editor open while the host automates.

### Production editor in validators

- **pluginval** 1.0.4, strictness 10, in process, on the candidate's VST3 (the same bytes as the bundle above): pass,
  editor tests included (`docs/evidence/pluginval-vst3-p3.txt`).
- **auval** on the installed candidate AU, after the install: `AU VALIDATION SUCCEEDED`, Component Version 0.4.0
  (0x400), on the first run (`docs/evidence/auval-p3.txt`). The AU of the public build also passes auval and pluginval
  in macOS CI (below).

### Three platforms (CI, public build)

Run 49458656884 on `b76102e` (the candidate's source), the public build without the private assets:

| Job | Build | Tests | Validators |
|---|---|---|---|
| macOS arm64 (AU, VST3) | pass | 5 of 5 | auval: AU VALIDATION SUCCEEDED; pluginval strictness 10, AU and VST3: pass |
| Linux x86-64 (VST3) | pass | 5 of 5 | pluginval strictness 10: pass, with two WebKitGTK assertions (Limitations, 10) |
| Windows x86-64 (VST3, MSVC) | pass | 4 of 4 | pluginval strictness 10: pass |

Later commits on the branch change documents and release records only.

## Limitations and what still needs the owner

The rendering architecture (pre-rendered Cycles images, not real-time PBR) departs from the intended pipeline. It is
recorded, with the reasons and a comparison with the reference pipeline, in [P3-RENDERING-ARCHITECTURE.md](P3-RENDERING-ARCHITECTURE.md),
for the owner's review after the audition: the audition does not approve it.

### Not verified, or verified only partly

1. **No DAW run.** Nothing here ran in Logic Pro (or any host). Automation from a host, Logic's preset menu, project
   save and reopen, two instances in one project, editor open and close during playback, CPU in a host: test-harness
   evidence only, until the owner's audition.
2. **AU: auval only, no pluginval.** The candidate's AU passed auval once installed (above). pluginval was run on its
   VST3, not on the AU: the AU of the same commit passed pluginval in macOS CI, built without the private assets.
3. **The 3D pedal runs only on macOS here.** The private assets are never in CI, so the Windows and Linux builds are
   the public build: the same page and bridge, drawing the flat editor. The 3D editor was exercised in WKWebView only
   (harness and pluginval on this machine). WebView2 and WebKitGTK open and close the editor under pluginval in CI; the
   page's start inside them is not checked there (the bridge is tested headless).
4. **No standard-resolution display.** Ratio 1 is WebKit's own 1x rendering in the harness (device scale override),
   not a physical 1x screen.
5. **The pedal is pre-rendered for one view** (P3-ASSETS, Approach). Cycles renders of the master, shown as rendered.
   While a knob turns, its wear and its insert's spin marks stay where the rest pose has them; only the pointer turns.
   Only the default state has a V03 reference: the other states (qualities, pressed buttons, bypass off, toggles on,
   turned knobs) are renders of the same master never compared with an approved image.
6. **Dash outlines widened** to 0.24 mm (twice the master's) to reach 3:1 at ratio 1: a change to the approved artwork,
   within the owner's P2 instruction, for the owner's visual acceptance.
7. **Memory.** The GLB (42.4 MB) is embedded in each plug-in binary. One open editor costs 751 MB (WebKit's content
   process 468 MB, its GPU process 213 MB) and each further editor about 611 MB: heavy in a session with several
   instances. Not optimized yet (owner: maximum quality first); the first saving would be to release the decoded
   images once the GPU has them, which changes nothing on screen.
8. **Harness runs with the screen locked.** The rendering checks ran with WebKit's occlusion detection switched off
   (above). What a covered or minimized editor does in a host, and that it redraws when shown again, is for the
   audition.
9. **Spun inserts** read sharper than in the V03 renders (above): for the owner's judgement.
10. **Linux: a WebKitGTK assertion in CI.** In run 49458656884 JUCE's WebKitGTK helper logged
    `webkit_web_view_load_request: assertion 'WEBKIT_IS_WEB_VIEW(webView)' failed` once in each of pluginval's two short
    editor tests (not in its 10 s editor test); pluginval passed. The previous run (`00e458e`) logged none, with the same
    runner image, the same WebKitGTK (2.50.4) and the same plug-in C++ (only the version number changed). JUCE's
    helper creates the view before it answers the window request that precedes the load, so the view may have failed
    to be created. Cause and effect (possibly a blank page in that editor) not established; the Linux editor has
    not been seen on a real Linux desktop.
11. **The brief was truncated** at its last word ("Record"); everything before it is applied.

### What only the owner can judge

The approved sound by ear (checklist §1), calibration decision 1 and the trim in a session (§2), the pedal against
the V03 renders and decisions 2 and 3 (§3), and every host behaviour (§4). [P3-AUDITION-CHECKLIST.md](P3-AUDITION-CHECKLIST.md)
lists them with what to try.
