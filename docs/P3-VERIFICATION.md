# P3 verification report (candidate 0.4.0-p3)

What was verified for the P3 production editor, on what, and by which kind of check. Design and decisions are in
[P3-INTEGRATION.md](P3-INTEGRATION.md); asset provenance in [P3-ASSETS.md](P3-ASSETS.md); what only the owner can
judge in [P3-AUDITION-CHECKLIST.md](P3-AUDITION-CHECKLIST.md).

**Status: prepared for the owner's acceptance gate.** Nothing installed, merged or published. The approved
0.3.1-presets AU stays installed.

## Levels of verification

Every result below names its level. They are not interchangeable.

| Level | What runs | What it can show | What it cannot |
|---|---|---|---|
| **Engineering editor** | the native JUCE editor (`FractureEditor`), kept for diagnostics (`FRACTURE_NATIVE_EDITOR=1`, or no WebView backend) | the processor's parameters, presets and state work without the web page | anything about the production editor |
| **Test harness** | the processor and the web editor in test executables: `fracture_plugin_tests` (headless, all platforms) and `fracture_editor_harness` (real windows and real WKWebViews, macOS) | the bridge, state, presets, page start, real-time safety, rendering, memory, teardown, under scripted conditions | a host's threading, its windows, its automation and its preset menus |
| **Production editor** | the plug-in bundle as built (AU, VST3) loaded by a validator (pluginval, auval), which opens its editor | the shipped binary loads, passes the format's checks, opens and closes its editor | how it looks and handles; a DAW's behaviour |
| **Real DAW** | the candidate in Logic Pro | everything a user meets | **not done: the owner's audition** |

## Candidate

CANDIDATE_SECTION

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

HARNESS_RESULTS

### Production editor in validators

VALIDATOR_RESULTS

### Three platforms (CI, public build)

CI_RESULTS

## Limitations and what still needs the owner

### Not verified, or verified only partly

1. **No DAW run.** Nothing here ran in Logic Pro (or any host). Automation from a host, Logic's preset menu, project
   save and reopen, two instances in one project, editor open and close during playback, CPU in a host: test-harness
   evidence only, until the owner's audition.
2. **AU not validated by auval before the audition.** auval sees only installed components, and installing would
   replace the approved 0.3.1 AU. The candidate's VST3 passed pluginval (above); the AU of the same commit passed auval
   and pluginval in macOS CI, built without the private assets (flat editor). The first auval run on this candidate's
   AU is part of the install step (checklist).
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
7. **Assets.** The GLB's size and the editor's memory are in the harness results (ASSET_FIGURES).
8. **The brief was truncated** at its last word ("Record"); everything before it is applied.

### What only the owner can judge

The approved sound by ear (checklist §1), calibration decision 1 and the trim in a session (§2), the pedal against
the V03 renders and decisions 2 and 3 (§3), and every host behaviour (§4). [P3-AUDITION-CHECKLIST.md](P3-AUDITION-CHECKLIST.md)
lists them with what to try.
