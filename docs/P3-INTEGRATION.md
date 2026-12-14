# P3: production WebView editor (JUCE integration of the V03-final design)

Status: **in progress** on branch `p3/webview-editor` (from `main` `bef88f6`). Not merged, not released, not installed.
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

**References, read only.** Yellow Punch (local checkout) and eight Prismatica files named in the brief (fetched read only,
not cloned, kept outside the repository). No code, text or asset was copied from either: FRACTURE's implementation is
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
- **Input meter:** peak of x × g_in over both channels, before AUTO GAIN, shown in **dBu peak** = 20·log10|x·g_in| + 12
  (the physical level at the pedal's input), with a mark at +12 dBu (DSP full scale). It keeps reading in bypass.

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

## 5. Assets

- The Blender master and every derived production asset (runtime GLB, baked textures, environment) stay outside Git and
  CI. A local build passes `-DFRACTURE_PRODUCTION_ASSETS=<dir>`; the directory's manifest records each file's sha256 and
  its source (master digest, export script, Blender version).
- Without it (public builds, CI) the WebView editor runs with its header, footer and accessible control panel, and shows
  that the production pedal is not included. Public CI therefore qualifies the bridge, state and native paths, not the
  production rendering.

## 6. Window sizes

Square sizes 620, 720 (default), 840, 980 logical px. The header and footer sit inside the square, so the pedal viewport
is shorter than the V03 720 × 720 render. The measured composition is reported in §8, not adjusted silently.

## 7. Open owner decisions

1. Output normalization by 1 / g_in (§3), or calibration on the input only. Measured trade-off (§3 table): with 1 / g_in,
   AUTO GAIN off keeps the level at every N and a correct N leaves the module's behaviour unchanged, but AUTO GAIN on
   with a wrong N moves the output by −(N − 12) dB (+19 dB at N = −10). Input-only would keep AUTO GAIN on level-constant
   and make AUTO GAIN off follow +(N − 12) dB. Implemented: 1 / g_in, pending the owner.
2. The window's header and footer reduce the pedal's size inside the square (§6).

## 8. Qualification

Pending.

## 9. CI

Main `bef88f6`: green after the macOS re-run (§1). This branch: pending.
