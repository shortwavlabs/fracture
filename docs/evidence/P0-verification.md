# P0 verification record (2026-12-13)

Scope: the P0 end-of-day gate in [ROADMAP.md](../ROADMAP.md). **Automated checks and
the owner's guitar audition are kept apart.** The audition (below) is a subjective
verdict by the owner; it is not a measurement, and the measurements are not an
audition.

**Status at the 2026-12-13 consolidation.** P0 DSP approved by the owner. These bytes
remain the regression reference for the engine with AUTO GAIN off (`p0_reference`).
The musical reference for the whole product is now candidate 0.3.1-presets
([ROADMAP.md](../ROADMAP.md#status-2026-12-13-p0-p1-and-the-factory-presets-approved)),
which includes P1 and the factory presets.

## Owner audition: P0 approved (subjective)

Reported by the owner on 2026-12-13, about the approved baseline below.

| | |
|---|---|
| Guitar | Vola OZ-7 QGM J1 |
| Host | Logic Pro 13, AU |
| Machine | Apple Silicon M5 Max |
| Rate, buffer | 48 kHz, 64 samples |
| Verdict | **P0 APPROVED** |

The owner's observations, not measured by any test:

- Overall: "It sounds absolutely fantastic!!!!"
- The reverb is lush, with a bit of modulation.
- The grain texture is complex, rich and glitchy, as intended.
- The randomization controls behave as expected.
- Real-time performance is excellent, with low perceived CPU use. No CPU figure was
  measured in Logic.

Which bytes were auditioned: the AU installed at
`~/Library/Audio/Plug-Ins/Components/FRACTURE.component`. Its whole tree matches
the preserved AU below (same tree digest), including permission bits.

## Approved baseline (musical regression reference)

| | |
|---|---|
| Record | [ops/releases/0.1.0-p0/manifest.json](../../ops/releases/0.1.0-p0/manifest.json): class `audition`, label `0.1.0-p0`. Records are never rewritten. Its digest of this file pins the version at its source commit `cf0264d` (`git show cf0264d:docs/evidence/P0-verification.md`); later edits to this file are expected |
| Preserved copy | `auditions/p0-approved-20261213/` in the owner's checkout. Local only and excluded from git; never overwritten or rebuilt |
| Independent backup | **Not yet made.** There is no external volume or restic on the machine; owner action required |
| Source | `23bb2a0`. This is inferred: the bundles were built at 15:54:52–15:55:26Z, the commit was made at 15:55:59Z with no source edits in between, and every later commit changes only docs, `ops/` and evidence. The manifest records the checkout at `cf0264d`, which is code-identical (`git diff 23bb2a0 cf0264d -- src tests CMakeLists.txt third_party scripts .gitmodules` is empty) |
| Configuration | Release, arm64, macOS 11.0 deployment target, Apple clang 21.0.0, CMake 4.5.1, JUCE 9.0.3; ad-hoc linker signature, not notarized |

| Bundle | Executable SHA-256 | Whole-tree digest ([manifests](../../ops/releases/0.1.0-p0/)) |
|---|---|---|
| AU `FRACTURE.component` (auditioned) | `906673f7b4fde95889ff4c51e3b1c07930df378b283811d7f6c85cea716be446` | `e0b82f8829c43103275fab9ae3bfd0c1dd8e50be64ad7c10c356aa0de613df7f` |
| VST3 `FRACTURE.vst3` | `81df85889bbb98813c671187d77633297b2b4c8a506f98edd31b476697ca1f7e` | `5c19aa416dd8dd6a86adb6567dadffabff22da233d20f668881c939cbb0fd8b2` |
| Standalone `FRACTURE.app` | `69a6113dc0d917b33db050ffd3f72bc129cc6b197bada3aa8a0b2be33ae4430b` | `68346aacefa1c6e2ad0f8901f13323a051774d4d02eedfcef1286ac5cc4079f3` |

The tree digest is the SHA-256 of a manifest listing each entry's type, permission bits,
content SHA-256 or link target, and relative path, in sorted order. A rebuild of
`23bb2a0` does not reproduce these bytes, because JUCE embeds build timestamps. P1
compares against the preserved bundles, or against renders made from them.

## What was tested

| | |
|---|---|
| Branch | `p0/beads-juce` |
| Code revision | `23bb2a0`. CTest, auval, pluginval and the Standalone launch check were run on binaries built from it. Later commits change docs only |
| Upstream | eurorack `f4cfa769`, stmlib `e3bd7c9c` (byte-identical, `scripts/verify-upstream.sh` passed) |
| JUCE | 9.0.3, `be29c81492b6151c8ea8d14c840e1311963b3a83` (submodule) |
| Toolchain | Apple clang 21.0.0 (clang-2100.4.1.1), CMake 4.5.1, Release, arm64, deployment target macOS 11.0 |
| Machine | Apple M5 Max, macOS 26.6.2 (25G83) |

SHA-256 of the binaries tested (ad-hoc linker signature, not notarized):

```
69a6113dc0d917b33db050ffd3f72bc129cc6b197bada3aa8a0b2be33ae4430b  Standalone/FRACTURE.app/Contents/MacOS/FRACTURE
906673f7b4fde95889ff4c51e3b1c07930df378b283811d7f6c85cea716be446  AU/FRACTURE.component/Contents/MacOS/FRACTURE
81df85889bbb98813c671187d77633297b2b4c8a506f98edd31b476697ca1f7e  VST3/FRACTURE.vst3/Contents/MacOS/FRACTURE
```

## Commands

```bash
git submodule update --init --depth 1 third_party/JUCE
cmake -S . -B build
cmake --build build -j 8
(cd build && ctest --output-on-failure)     # oracle_render, engine_tests, plugin_tests
scripts/verify-upstream.sh                  # vendored copy vs a fresh fetch of both pins
auval -v aufx Frct SwLb                     # after copying the AU to ~/Library/Audio/Plug-Ins/Components
pluginval --strictness-level 10 --validate-in-process --validate <FRACTURE.vst3 | FRACTURE.component>   # pluginval 1.0.4
```

## Automated results (all executed; all passed)

| Check | How | Result |
|---|---|---|
| Upstream identity | `verify-upstream.sh`: fresh fetch, `shasum -c` of 48 files | identical |
| Oracle output | `beads_oracle`: unmodified upstream, 8 scenarios at native cadence | finite and nonzero in all 8 |
| Integrated core vs upstream | `TestCoreMatchesOracle` | **bit-identical** in all 8 scenarios: all four qualities, mono, freeze and seed, delay mode, extreme feedback |
| Uninitialised memory | `TestFillIndependence`: engine memory pre-filled with 0xFF | identical to upstream |
| Instance isolation | `TestInstanceIsolation`: two instances interleaved on one thread, and on two threads; seed 7 | each bit-identical to the oracle; a seed changes the output and repeats exactly |
| Pot laws | `TestPotLaws`: detune detents ±12/±24, attenuverter centre, dead zone and ±1, normal | as `cv_reader.h` |
| Host block size | `TestBlockSizeIndependence`: 44.1, 48 and 96 kHz × Digital and Dirty Tape; blocks of 512, 1, alternating 0/37, random 0–2047 | identical output, no FIFO errors |
| Rate bridge dry path | `TestLatencyAndBypass`, mix 0 (dry error vs. 0.75 × input delayed by the latency) | Digital and Clean Tape: −138.7 dB at 48 kHz, −88.4 dB at 44.1 kHz, −87.0 dB at 88.2 kHz, −84.9 dB at 96 kHz. Vintage Digital about −67 dB at every rate (its 12-bit path). Dirty Tape gain −0.08 dB (wow and flutter prevent a sample comparison) |
| Latency | same | 85 (44.1 kHz), 92 (48 kHz), 166 (88.2 kHz), 180 (96 kHz) samples, the same for every quality |
| Bypass | same | output is exactly the input delayed by the latency, every rate and quality |
| Stability | `TestStability`: 30 s, feedback, reverb and all four randomizers at maximum, stereo input at 1.5 × full scale; 3 rates × 4 qualities | finite, peak < 2.0, never silent, no FIFO errors |
| Behaviour at 48 kHz Digital | `TestBehaviour` | wet output audible; Freeze sustains (frozen tail > 2 × unfrozen); gated Seed presses create grains (> 4 × none); delay mode (Size at maximum) audible |
| Deferred quality change | `TestDeferredQualityChange` | not applied while frozen and reported as pending; applied after unfreezing |
| Plug-in layouts and audio | `plugin_tests`: mono→stereo and stereo→stereo at 44.1, 48 and 96 kHz, 4 s of synthetic plucked input | latency 85, 92 or 180; finite; output RMS 0.061–0.065 |
| State | `plugin_tests`: 17 parameters set, saved, restored into a new instance; junk state | restored exactly, except Freeze and Seed, released by design; junk ignored |
| Audio-thread allocations | `plugin_tests`: macOS `malloc_logger` on the audio thread, over 3,600 callbacks of 256 frames at 48 kHz with automation of 7 parameters (including Freeze, Seed, quality and bypass) every callback, set from the audio thread. Run with the editor closed and with it open. A positive-control `malloc` inside the window must be counted | **0 allocations** in both runs; positive control counted |
| Editor | `plugin_tests` snapshot ([editor-P0.png](editor-P0.png)) | renders; labels and value readouts correct |
| AU validation | `auval -v aufx Frct SwLb` ([log](auval-P0.txt)) | AU VALIDATION SUCCEEDED (17 parameters, latency and tail properties) |
| pluginval, VST3 | pluginval 1.0.4, strictness 10, in process ([log](pluginval-vst3-P0.txt)) | **SUCCESS**. All 25 test groups ran, including the editor, the editor opened while processing, audio at 44.1/48/96 kHz with blocks of 64–1024, state restoration, automation, parameter thread safety, buses and parameter fuzzing. Steinberg's VST3 validator was skipped: no validator path was set |
| pluginval, AU | same, on the installed AU ([log](pluginval-au-P0.txt)) | **SUCCESS**. All 25 groups ran, and the embedded auval exited 0. One warning, "Current program is -1", in the programs test: FRACTURE has a single program, and the cause has not been investigated further |
| Standalone launch | `open` the app; check the process after 6 s; terminate it (SIGTERM); compare `~/Library/Logs/DiagnosticReports` before and after | still running after 6 s. The crash-report folder was readable, with 18 entries before and after, none for FRACTURE. Audio I/O with a real interface was not exercised |

### Wet level and onset (basis for the default Density and Mix)

A probe against the engine: 48 kHz, mono, plucked input every 0.5 s (input RMS
0.115), Time 0.2, Size 0.55, Shape 0.4, Feedback 0.3, Mix 1. Wet RMS was taken over
the last 5 s of 20 s.

| Density | Reverb | Wet vs input |
|---|---|---|
| 0.65 | 0.3 | −31.3 dB |
| 0.80 | 0.3 | −20.3 dB |
| 0.85 | 0.3 | −14.1 dB |
| 0.90 | 0.3 | −12.5 dB |
| 0.95 | 0.3 | −9.7 dB |

Upstream's mix law is dry = 1 − m², wet = m(2 − m), so at Mix 0.5 the wet keeps that
ratio against the dry. The defaults are therefore Density 0.9 and Mix 0.6, which put
the wet about 10 dB under the dry with this input. These are levels, not an audition.

**Onset.** Time sets how far back the grains read, so the wet output stays silent
until the buffer has filled that far. This happens at start, after a quality
change, and when the plug-in is loaded. With Density 0.8 the first wet output
appeared at 1.75 s (Time 0.2), 4.0 s (Time 0.5) and 8.2 s (Time 1.0); at Time 0 it
was immediate.

### Exactly what the allocation check covers

- It counts heap allocations (malloc, calloc, realloc and `operator new`) made on the
  audio thread only.
- The first 400 callbacks are excluded as warm-up. A new thread's first use of
  `thread_local` storage (the RNG overlay) can allocate once.
- It does **not** detect locks. By inspection, FRACTURE's `processBlock` takes none.
  When a host automates from the audio thread, JUCE's
  `AudioProcessorParameter::setValueNotifyingHost` takes `listenerLock`. That lock
  belongs to JUCE; the FRACTURE editor registers no parameter listeners, it polls.
- In the editor-open run, the message thread is not running while audio runs. It
  shows that the editor adds no audio-thread work. It is not a concurrency stress
  test of the editor.

## P0 gate status

| Gate | Status |
|---|---|
| Pinned sources, licences inspected, reproducible build | **Pass** for the sources and licences. The build uses tracked files only: `git status --ignored` shows nothing but `build/` and `.agent-state/`. It has not been rebuilt from a fresh clone |
| Oracle finite nonzero output; seeded adapter evidence | **Pass**, bit-identical |
| Standalone starts, plays input and wet effect, bypasses safely | Starts: **pass**. Wet processing and bypass: **pass headless**. Live interface input: **pass (owner audition, Logic AU, 48 kHz / 64)** |
| Controls respond musically; Freeze; Seed | Parameter path, laws and behaviour: **pass (automated)**. Musical response: **approved by the owner**. Freeze-off resume was not reported separately |
| 48 kHz Digital; 44.1 kHz | **Pass (automated)** at both. Vintage Digital, Clean Tape, Dirty Tape and delay mode pass the same automated checks but are **unauditioned**, and the editor labels them so |
| State, no audio-thread allocation or locking, finite output, block sizes, feedback, multi-instance | **Pass** as measured above. Multi-instance is verified at engine level, not with two plug-in instances in a host |
| Owner guitar audition | **Approved 2026-12-13** (subjective; see above) |

## Not tested

- Instrumented host tests. The owner played the AU in Logic Pro 13, but no session save and reopen, automation or offline render in a host was checked.
- Steinberg's VST3 validator. pluginval skipped it, since no validator binary was found on this machine.
- Host rates above 96 kHz; 88.2 and 96 kHz were exercised at engine level only.
- CPU load in a host; Intel and universal builds; Windows and Linux.
- Signing, notarization and installer: the bundles are local, ad-hoc signed builds.

## Known residuals

1. **Input conditioning omitted.** There is no AGC and no tape soft clip (see
   [UPSTREAM-MODIFICATIONS.md](../UPSTREAM-MODIFICATIONS.md) §4). Hot input in the
   tape modes will be harsher than on the hardware.
2. **Quality change cost.** Changing quality clears about 1.5 MB of delay memory on
   the audio thread, as the hardware does. It does not allocate and is bounded, but
   it is a CPU spike, hidden behind a 5 ms fade.
3. **Seed by automation.** In Continuous seed mode, a press from host automation
   alone does not switch to gated. The editor's SEED / TAP button does.
4. **The JUCE Standalone mutes input by default.** Untick "Mute audio input" in
   Options → Audio/MIDI Settings.
5. **Portability.** Upstream variable-length arrays block MSVC. JUCE 9.0.3 is pinned
   as requested; other Shortwav Labs projects use 9.0.5.
6. **Not saved in state.** The captured audio buffer is not stored with the session.
7. **Wet onset.** After start, loading or a quality change, the wet signal is silent
   for about 1.7 s at the default Time, and longer at high Time (see above). This is
   upstream behaviour, not a dropout.
