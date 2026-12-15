# P3: production WebView editor (JUCE integration of the V03-final design)

> **From candidate 0.4.1-p3-glb on (now 0.4.2-p3-glb) the pedal is no longer rendered frames.** It is the PBR GLB lit
> in three.js: the P3 GLB recovery record (private, not in this repository) section 15 has the integration and its results. This file
> still describes candidate 0.4.0-p3 and is kept as the record of that candidate (the GLB editor was approved on 2026-12-15, and the rendered-frame build tools were then removed: last present at `a990c6d`); everything outside the pedal's
> drawing (bridge, parameters, presets, state, chrome, lifecycle) is unchanged.

Status: **at the owner's acceptance gate** on branch `p3/webview-editor` (from `main` `bef88f6`). Not merged, not
released; the candidate AU is installed for the owner's audition.
The installed approved candidate (0.3.1-presets) stays in place until the owner authorizes another install.

## 1. Baseline and audit

| Item | State |
|---|---|
| Source | `main` `bef88f6` (PR #5 merge); this branch adds the editor, calibration, output trim, user presets and host programs |
| Skills | Shortwav Labs agent-skills `68827dc3` (installed revision of every skill used): juce-plugin, guitar-dsp, dsp-engineer, guitar-gear-modeling, -materials, -qa, guitar-product-render, development-coordination, agent-handoff, instruction-governance, resource-budgeting, research-provenance, release-governance, workspace-housekeeping |
| Storage | storage guard preflight ok: 1.13 GB of the 10 GB audio-plugin profile; no `ops/storage.json` (profile defaults) |
| Blender master | `fracture_v03_final.blend` sha256 `9391db39…5a1d`, verified against the frozen hash list; `mapping_v03.json` `86cbdcea…7357` is byte-identical to `docs/design/p2-mapping-v03.json`. The master is read only; exports use a derived scene |
| Main CI on `bef88f6` | run 49377358060 attempt 1: the macOS job was cancelled after ~15 min with no runner assigned (no step ran; the same on `953e786`, cause not determined). Attempt 2 (re-run of the failed job): macOS success on runner 1000001710; Linux and Windows success. Gap closed |
| Brief | the owner's P3 brief ends at the word "Record" (truncated); everything before it is applied |

**References, read only.** Two earlier Shortwav Labs plug-ins named in the brief (kept outside the repository). No code, text or asset was copied from either: FRACTURE's implementation is
written for this repository against the public agent-skills references (`webview-ui.md` polled relay attachments,
`threejs-webview-ui.md`, `user-presets.md`, `parameter-management.md`, `host-automation-and-editor-sync.md`). Where
FRACTURE follows a Shortwav convention established there (calibration range and default, trim range, preset file rules),
this document says so.

## 2. Control contract (from `p2-mapping-v03.json`)

| Visual | Parameter | Kind | Law (normalised `u`) |
|---|---|---|---|
| DENSITY, TIME, SIZE, SHAPE, PITCH, FEEDBACK, MIX, REVERB knobs | `density` … `reverb` | float [0, 1] | angle = −150° + 300° × u; reset = parameter default |
| TIME/SIZE/SHAPE/PITCH RND trims | `timeRandom` … `pitchRandom` | float [0, 1] | as the knobs |
| AUTO GAIN toggle | `autoGain` | bool | OFF −16°, ON +16° |
| SEED CONT. toggle | `seedMode` | choice {Continuous, Gated} | ON = Continuous (index 0) |
| FREEZE toggle | `freeze` | bool | |
| MODE button + mode LED + mode text | `quality` | choice ×4 | press: `(q + 1) % 4`; LED colour per mapping |
| SEED / TAP button | `seed` (+ `seedMode`) | momentary | press: Continuous→Gated, seed = 1; release: seed = 0; hold ≥ 4 s: back to Continuous |
| BYPASS footswitch + LED | `bypass` | bool, latching | LED lit while bypass is off |
| `<` / `>` | (preset step) | action | previous / next factory or user preset |
| Display | preset name | text | Doto, single line, 15 cells, truncated with `...` |

Every control has one relay; the page never writes defaults into the processor.

## 3. Signal path, calibration and output trim

```
host in x ──► ×g_in ──► [rate bridge ► InputStage (AUTO GAIN | unity + per-media clip) ► Beads core ► rate bridge] ──► ×(trim / g_in) ──┐
         └──► dry delay (raw x, latency-aligned) ───────────────────────────────────────────────────────────── bypass crossfade ─┴─► out
```

- **House reference:** DSP full scale (the Beads codec's 0 dBFS) = **+12 dBu**.
- **Calibration** N ("0 dBFS = N dBu", −10 to +24 dBu in 0.5 dB steps, default +12): g_in = 10^((N − 12) / 20). A host
  sample x of an interface whose 0 dBFS is N dBu is x × g_in at the DSP's scale. At N = 12, g_in = 1.0 exactly.
- **Position:** before AUTO GAIN and the per-media conditioning, at the host rate. With AUTO GAIN on, the input stage
  normalises whatever arrives; with it off, calibration sets how hard the input meets each medium's clip.
- **Output normalization:** the wet output is divided by g_in, so the module's output is returned at the interface's
  scale (the Shortwav convention). Consequence: with AUTO GAIN off and below clip, MIX fully dry equals the bypass level
  at every calibration; with AUTO GAIN on, a higher calibration lowers the output by (N − 12) dB, as recording a fixed
  module output through a hotter interface would.
- **Output trim** `outputTrim`: −24 to +12 dB, 0.01 dB steps, default 0 dB (exactly 1.0), automatable, on the wet term
  only. Factory presets never change it; user presets store it.
- **Bypass** stays the raw, latency-aligned dry input: neither calibration nor trim reaches it.
- **Smoothing:** both gains move multiplicatively over 50 ms. Audio already in the grain buffer, delay or reverb plays
  back at the new output normalization.
- **Neutral equivalence:** at N = +12 and trim 0 dB both gains are exactly 1.0f and fold into existing products, so the
  P0 reference digests and the factory preset evidence are unchanged (§8).
- **Calibration × AUTO GAIN, measured** (`TestCalibrationMatrix` in `tests/engine_tests.cpp`, a 6 s guitar phrase,
  ungated loudness from 1 s; Digital shown, the other media agree within 0.3 dB except where noted):

  | Case | AUTO GAIN | N = −10 | 0 | +12 | +18 | +24 |
  |---|---|---|---|---|---|---|
  | A. Same dBu signal (interface scales the digital level): output − input, dB | off | −4.87 | −4.87 | −4.87 | −4.87 | −4.87 |
  | | on | +4.35 | +4.35 | +4.35 | +4.35 | +4.35 |
  | B. Fixed digital input, N moved: output, LUFS | off | −22.6 | −22.5 | −22.5 | −22.5 | −22.6 |
  | | on | **+6.6** | −2.4 | −13.3 | −18.8 | −25.9 |

  A: when N matches the interface, the module behaves identically at every N (largest change 0.0000 dB, every medium,
  both AUTO GAIN states). B, AUTO GAIN off: the level stays put; Dirty Tape drops 0.9 dB at +24 (less drive). B, AUTO
  GAIN on: the input stage removes the level and 1 / g_in puts back −(N − 12) dB, so a **wrong** low N makes the output
  up to 19 dB louder than at the house reference; the first pluck after silence then peaks at 1.49 (input 0.50) at
  N = −10, against 0.68 at +24. This is decision 1 below.
- **Input meter:** peak of x × g_in over both channels since the last editor tick (30 Hz), before AUTO GAIN, shown as
  20·log10|x·g_in| dB from −60 to 0, where 0 dB is the module's full scale (+12 dBu at the pedal's input). It turns hot
  above −1 dB and keeps reading in bypass. The audio thread only keeps a running peak (an atomic); the editor takes it.

## 4. State

| Item | Kind | Saved in host state | Presets |
|---|---|---|---|
| 12 pots, freeze, seed, bypass, autoGain, seedMode, quality | parameters (unchanged IDs and hints) | yes | factory and user |
| `outputTrim` | new parameter, version hint **3** (AU order: last) | yes | user only |
| input calibration | non-parameter state, not automatable; host notified on change | yes (default +12 when absent) | never |
| editor size (620 / 720 / 840 / 980) | non-parameter state | yes | never |
| license | none (placeholder UI, nothing stored) | no | never |
| last program applied (host program list) | non-parameter state | yes (default 0) | never |

Host programs are the ten factory presets in their fixed order. `getCurrentProgram()` is the matching preset, else the
last one applied. The last program is saved so that a VST3 host replaying its stored Program value after restoring an
edited project applies nothing (tested, with a negative control). A host that sends a *different* program applies it.
Thread: in JUCE 9.0.3 the VST3 processor's Program parameter is a plain `AudioParameterInt`; `setCurrentProgram` is
called only by the edit controller's `ProgramChangeParameter::setNormalized`, on the message thread. The AU wrapper
calls it from the host's property call (`kAudioUnitProperty_PresentPreset`).

`stateVersion` stays 1: older states restore with calibration +12, trim 0 dB and size 720.

The selection shown (dropdown, display): a new instance has the Fracture preset selected, so an edit reads "Fracture
(modified)". A restored project selects nothing, since its values come from the host; it shows the factory preset its
values equal, if any.

## 5. Assets

- The Blender master and every derived production asset (renders, runtime GLB) stay outside Git and CI. A local
  build passes `-DFRACTURE_RUNTIME_ASSETS=<dir>` (the folder holding `fracture_runtime.glb`); its manifest records each
  file's sha256 and source (master digest, scripts, Blender version). See `docs/P3-ASSETS.md`.
- Without it (public builds, CI) the same page draws a flat pedal from the same layout (`docs/design/p3-layout.json`):
  every control, LED, legend and the live display, with no 3D model. Public CI therefore qualifies the bridge, state,
  page and native paths, not the production rendering.
- The page is bundled into the plug-in (JUCE binary data), served by the WebView's resource provider under a strict CSP
  (no network, no inline script). Third-party code: three.js 0.187.0 (MIT, licence kept in the bundle), the Doto font
  (OFL-1.1, `web/fonts/Doto-OFL.txt`).

## 6. Window sizes

Square sizes 620, 720 (default), 840, 980 logical px, chosen in the footer and saved with the session. A size that does
not fit the screen (with a 40 px allowance) falls back to the largest one that does, at open and on change; the choice
itself is kept. The page scales with the window (no stretching): the V03 front camera (orthographic, 140 mm) fills the
square, so the pedal keeps the V03 composition at every size. The header and footer sit in the camera's top and bottom
margins (14 mm each, 72 px at 720), over the frame rather than over the pedal; nothing is shrunk.

## 7. Open owner decisions

1. Output normalization by 1 / g_in (§3), or calibration on the input only. Measured trade-off (§3 table): with 1 / g_in,
   AUTO GAIN off keeps the level at every N and a correct N leaves the module's behaviour unchanged, but AUTO GAIN on
   with a wrong N moves the output by −(N − 12) dB (+19 dB at N = −10). Input-only would keep AUTO GAIN on level-constant
   and make AUTO GAIN off follow +(N − 12) dB. Implemented: 1 / g_in, pending the owner.
2. Composition (§6): the header and footer are placed in the V03 camera's empty margins instead of shrinking the pedal.
   Reported for the owner's acceptance; the alternative is a smaller pedal with the chrome outside it.
3. Dash outline width (§10): 0.24 mm in the production assets, twice the master's 0.12 mm, to keep every mode-legend
   dash at 3:1 at ratio 1 (the owner's P2 instruction: widen minimally if needed). For the owner's visual acceptance.
4. Version 0.4.0 (AU 0x400): the P3 candidate's version, chosen here; `outputTrim` is the only new parameter (version
   hint 3), so Logic keeps 0.3.1 automation.
5. Rendering architecture: the pedal is pre-rendered by Cycles instead of shaded in real time from PBR materials, a
   departure from the intended Blender → GLB → Three.js pipeline ([P3-RENDERING-ARCHITECTURE.md](P3-RENDERING-ARCHITECTURE.md)).
   For the owner's review after the audition.

## 8. Qualification

Recorded as it is run; macOS arm64, Release, unless stated.

- **Tests.** `ctest`: 5 of 5. `fracture_plugin_tests` checks the bridge, the 18 mapped controls against the processor,
  gestures, teardown mid-drag, presets, calibration, sizes, and audio-thread allocations (§10).
- **Page in a real WKWebView.** `fracture_editor_harness` (test only, macOS, never shipped) opens the web editor in real
  windows, without a host or an install. `--shots <dir>` starts the page at each size and writes the WKWebView's own
  snapshots at two device pixel ratios: the screen's (2) and 1. Ratio 1 is rendered by WebKit itself (WKWebView's
  test-only device scale override): the page reports `devicePixelRatio` 1.00 and lays out, draws its canvases and sizes
  its WebGL buffer for it; it is not a downscale. Full-page images at ratio 1 are 1:1 (720 x 720 at 720 px); the display
  crops have the same pixel size at both ratios, the ratio-1 crop being the visibly softer 1x rendering scaled up. The page re-lays out when its ratio changes (a window
  moved between displays). No 1x display is attached here: a real non-Retina screen is not tested. The harness
  switches off WebKit's window occlusion detection (test-only SPI): with it on, a covered window or a locked screen
  makes the page hidden, WebKit stops animation frames, and the page's on-demand drawing stops after its first frame.
  Each pass prints the page's visibility.
- **Rendered pedal** against the V03 render, states, memory: P3-VERIFICATION (production web editor).
- **Display** (brief §9), harness `--names` and `--name`: the 10 factory names at 620, 720, 840 and 980 px, ratios 2
  and 1, each on one line, centred on the 89 x 7 lattice, the same dots at every size; a long user preset name
  ("Midnight Cathedral Swell") shows as `MIDNIGHT CAT...` in the window at every size, the full name in the menu and
  the display's tooltip. The text never shrinks: truncation is by cell count (15; 12 and "..."), not by width.
- **Preset menu in WebKit** (§4). (1) Under churn (`--instances 2 --churn`: another instance saved and deleted a user
  preset and MIX was automated every 1.5 s): the open menu (WebKit's native pop-up) showed the status row first,
  fixed and disabled, then the 10 factory presets in order and the user section; no hidden or empty row; it did not
  move while the list changed; choosing Tape Echo meanwhile loaded Tape Echo (display, MODE text and LED followed).
  (2) Deterministic (`--doomed 30`: one save before the editors open, exactly one delete 30 s after, nothing else):
  instance 1's menu opened before the delete still offered "Doomed Preset" after it; choosing it was refused ("This
  preset no longer exists."), the selection and values unchanged (the selection log shows no change). This run found a
  defect: the next opening still listed the deleted preset, because a list change waited for the menu to lose focus,
  and it keeps focus after a choice. Fixed: a waiting list is applied before the menu can open again (`mousedown`,
  `keydown`) or once it has closed (`change`, `blur`). Re-run (`--doomed 20`): refused as before, and the next opening
  listed the factory presets only, with no empty User group. Entries are keyed by name (`f:<index>`, `u:<name>`), and
  the refusal has a unit test. Closing the windows tore every editor down cleanly (exit 0).
- **pluginval** 1.0.4, strictness 10, the candidate's VST3 with the 3D editor: pass (local, `b76102e`). AU: macOS CI only, since validating it
  locally means installing over the 0.3.1 candidate.

## 9. CI

Main `bef88f6`: green after the macOS re-run (§1). Branch runs:

| Commit | Linux | macOS | Windows | Note |
|---|---|---|---|---|
| `848bef5` | failed | passed | skipped | SIGPIPE in `fracture_plugin_tests` (below); Windows needs Linux's oracle renders |
| `7fbbbae` | passed | passed | failed | `fracture_plugin_tests` exit `0xc0000409` at start: `setvbuf (stdout, nullptr, _IOLBF, 0)` is an invalid parameter to MSVC's CRT (size 0); now `_IONBF` |
| `00e458e` | passed | passed | passed | run 49416615527; Windows 4 / 4 tests; the WebView2 package matched its pinned sha256 |
| `b76102e` | passed | passed | passed | run 49458656884, the candidate's source; Linux pluginval logged two WebKitGTK assertions (P3-VERIFICATION, Limitations) |

Linux SIGPIPE: for a plug-in, JUCE's WebKitGTK helper `dlopen()`s the plug-in's `.so`; in a test executable it was
handed the executable, which glibc will not load, so the helper exited and JUCE's first write to it raised SIGPIPE. The
tests now run the helper as a JUCE standalone app does (the executable re-executed with `--juce-gtkwebkitfork-child`);
the plug-in path is what pluginval exercises on the Linux VST3.

## 10. Editor

- `FractureWebEditor` (`src/plugin/WebEditor.*`) hosts the page; `FRACTURE_NATIVE_EDITOR=1` or a missing WebView backend
  opens the native engineering editor (`FractureEditor`), kept for diagnostics.
- **One authority.** Each parameter has one JUCE `WebSliderRelay`, linked by `PolledWebLink`
  (`src/plugin/PolledWebLink.h`): a 30 Hz message-thread timer compares each parameter with the value last sent. No
  parameter listener is attached, so host automation on the audio thread posts nothing. JUCE's stock
  `WebSliderParameterAttachment` allocates there (the negative control in `plugin_tests` counts 639 allocations in 3600
  callbacks; the editor's count is 0). Page edits are wrapped in begin/end gestures (one per drag); a value off a step is
  snapped and the snapped value is sent back.
- **Native functions:** `fractureSync` (the page's start: every value, text and status again), `fracturePreset`
  (factory, step, user load, save, rename, delete), `fractureCalibration`, `fractureSize` and `fractureSeed` (press and
  release, as the hardware). Arguments are checked; a malformed call is refused and changes nothing.
- **Status** (`fractureState`): preset selection and modified mark, factory names, user names (cached by the library's
  revision: the disk is not scanned at 30 Hz), calibration, size. Sent on change only, so every editor of the process
  (several instances) sees a save, rename or delete on its next tick.
- **Teardown:** the timer stops, a held SEED is released, an open drag's gesture is ended, and on macOS the WKWebView's
  `__JUCE__` script handler and user scripts are removed (`WebViewTeardown_mac.mm`).
- **Page:** `web/` (no framework; esbuild 0.28.2, target es2020 / Safari 14.1). The mock backend is used only outside the
  plug-in (a plain browser) and says so on the page.
- **Pedal** (`web/src/scene.js`): Cycles renders of the master for the editor's fixed orthographic camera, shown as
  rendered (sRGB, no lighting or tone mapping in the browser): the default frame, each switch, button and LED group in
  each state over it, the display's lit dots cell by cell, the spun inserts, and each knob and trim as frames over one
  repeat of its flutes (the two frames either side of the angle, each turned the rest of the way, blended); only the
  pointer turns as a mesh, shaded from a matcap of its paint. Every render is drawn through one filter: each screen
  pixel averages the render's texels under its footprint (up to 8 x 8 taps, premultiplied alpha), so the 28 px/mm
  renders (knobs 14) reduce cleanly to every window size and ratio. Hit testing stays with the page's own controls.
  How the renders are made and checked: `docs/P3-ASSETS.md`.
