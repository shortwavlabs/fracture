# P0 verification record (2026-12-13)

Scope: the P0 end-of-day gate in [ROADMAP.md](../ROADMAP.md). **Automated checks and
the owner's guitar audition are kept apart.** No audition has happened yet. A passing
build or test run is not a passing audition.

## What was tested

| | |
|---|---|
| Branch | `p0/beads-juce` |
| Code revision | `657329c`. CTest and auval were re-run on binaries built from it. The commit adding this record changes docs only |
| Upstream | eurorack `f4cfa769`, stmlib `e3bd7c9c` (byte-identical, `scripts/verify-upstream.sh` passed) |
| JUCE | 9.0.3, `be29c81492b6151c8ea8d14c840e1311963b3a83` (submodule) |
| Toolchain | Apple clang 21.0.0 (clang-2100.4.1.1), CMake 4.5.1, Release, arm64, deployment target macOS 11.0 |
| Machine | Apple M5 Max, macOS 26.6.2 (25G83) |

SHA-256 of the binaries tested (ad-hoc linker signature, not notarized):

```
92030a467418de4c630d2a1a531a26c29533e181cd7982124af7df4198f03678  Standalone/FRACTURE.app/Contents/MacOS/FRACTURE
39ffe0dfbd01318472f14097d55248d60ecdf290a2196593168d582b28237f8e  AU/FRACTURE.component/Contents/MacOS/FRACTURE
e5c6260d497a9e34b3da38b6965c144591c6dbeb25d4437ab891edf9da24946e  VST3/FRACTURE.vst3/Contents/MacOS/FRACTURE
```

## Commands

```bash
git submodule update --init --depth 1 third_party/JUCE
cmake -S . -B build
cmake --build build -j 8
(cd build && ctest --output-on-failure)     # oracle_render, engine_tests, plugin_tests
scripts/verify-upstream.sh                  # vendored copy vs a fresh fetch of both pins
auval -v aufx Frct SwLb                     # after copying the AU to ~/Library/Audio/Plug-Ins/Components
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
| Plug-in layouts and audio | `plugin_tests`: mono→stereo and stereo→stereo at 44.1, 48 and 96 kHz, 4 s of synthetic plucked input | latency 85, 92 or 180; finite; output RMS about 0.064 |
| State | `plugin_tests`: 17 parameters set, saved, restored into a new instance; junk state | restored exactly, except Freeze and Seed, released by design; junk ignored |
| Audio-thread allocations | `plugin_tests`: macOS `malloc_logger` on the audio thread, over 3,600 callbacks of 256 frames at 48 kHz with automation of 7 parameters (including Freeze, Seed, quality and bypass) every callback, set from the audio thread. Run with the editor closed and with it open. A positive-control `malloc` inside the window must be counted | **0 allocations** in both runs; positive control counted |
| Editor | `plugin_tests` snapshot ([editor-P0.png](editor-P0.png)) | renders; labels and value readouts correct |
| AU validation | `auval -v aufx Frct SwLb` ([log](auval-P0.txt)) | AU VALIDATION SUCCEEDED (17 parameters, latency and tail properties) |
| Standalone launch | `open` the app, running after 6 s, system log checked, then quit | started; no crash or error logged (run on the `98c791c` build; later changes are a comment and a readout string) |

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
| Pinned sources, licences inspected, reproducible build | **Pass** |
| Oracle finite nonzero output; seeded adapter evidence | **Pass**, bit-identical |
| Standalone starts, plays input and wet effect, bypasses safely | Starts: **pass**. Wet processing and bypass: **pass headless**. Live interface input: **owner audition pending** |
| Controls respond musically; Freeze; Seed | Parameter path, laws and behaviour: **pass (automated)**. Freeze-off resume and the musical response: **owner audition pending** |
| 48 kHz Digital; 44.1 kHz | **Pass (automated)** at both. Vintage Digital, Clean Tape, Dirty Tape and delay mode pass the same automated checks but are **unauditioned**, and the editor labels them so |
| State, no audio-thread allocation or locking, finite output, block sizes, feedback, multi-instance | **Pass** as measured above. Multi-instance is verified at engine level, not with two plug-in instances in a host |
| Owner guitar audition | **Not done** |

## Not tested

- Real guitar through an audio interface (the owner's audition).
- Any DAW host (Logic, Live, Reaper). The VST3 builds, but no validator checked it.
  pluginval is not installed and was not downloaded.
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
