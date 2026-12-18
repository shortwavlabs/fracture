# Upstream modifications and deviations

Baseline: Beads DSP and stmlib at the revisions pinned in
[third_party/eurorack/UPSTREAM.md](../third_party/eurorack/UPSTREAM.md) (eurorack
`f4cfa769`, stmlib `e3bd7c9c`). The vendored copy is byte-identical to upstream
(`SHA256SUMS`, `scripts/verify-upstream.sh`). This file lists every change to upstream
code, every firmware behaviour FRACTURE reproduces outside upstream code, and every
deliberate omission. Last updated 2026-12-13 (P1A: portability overlays; P1B: input gain control). Checked again at the 2026-12-13 consolidation: the factory-preset work (PR #3) changed no DSP and no upstream file. Against `p1/qualification` it adds `src/engine/factory_presets.h`, the preset selector in the plug-in and the version number; `third_party/` and the JUCE pin are unchanged.

## 1. Modified upstream source

| File | Change | Reason |
|---|---|---|
| `stmlib/utils/random.h`, `random.cc` | `Random::rng_state_` becomes `static thread_local` (marker `FRACTURE_RNG_PATCHED`) | Instance safety |
| `beads/dsp/processor.cc`, `beads/dsp/granular_processor.h`, `beads/dsp/trigger_generator.cc` (P1) | Their variable-length arrays (4, 7 and 1) become fixed arrays of `kFractureMaxBlockSize` = 24 frames, the firmware's `kMaxCodecBlockSize`, declared in the overlay's `beads/fracture_block_size.h` and asserted; FRACTURE passes at most 12 | Portability: MSVC rejects VLAs |
| `beads/resources.cc` (P1) | Its two empty pointer tables (`lookup_table_i16_table`, `lookup_table_i8_table`, referenced nowhere) get one null entry. Patched when CMake configures, into the build tree, instead of copying 450 KB; configuring fails if the upstream text is not found | Portability: MSVC rejects zero-size arrays |
| `beads/dsp/delay_controller.cc` (P1) | When a tap interval truncates to zero samples, `max_delay_ / slice_duration` returns 0 explicitly instead of dividing by zero | Portability: the firmware's Cortex-M core (its reset state does not trap division by zero) and Apple arm64 both return 0; x86 raises SIGFPE. Found by the first Linux CI run (`p0_reference` crashed) and located with UBSan |
| `beads/gain_control.h`, `gain_control.cc` (P1B) | `Process()` takes float frames instead of the codec's 32-bit integers (no int32 conversion), the codec driver header is not included, and `Init(reset)` starts the manual gain at unity instead of zero | Adaptation: a host delivers floats, and the driver is hardware. The firmware's zero start fades manual gain in after power-up; FRACTURE starts settled. With 24-bit input and that start state, both gain paths are bit-identical to the unmodified file in all three soft-clipping modes (`input_stage_tests`). One exception, excluded from that stimulus: a host's −0.0 stays −0.0, where the codec path turns it into +0.0; the two are equal as numbers but not as bits |
| `beads/dsp/delay_line.h` (P1) | The two 12-bit `Item` specializations keep their pair of 12-bit samples in 3 explicit bytes (`FracturePacked12x2`) instead of GCC packed bitfields | Portability: MSVC lays out those bitfields in 4 bytes, so the delay buffer, sized for 3, would overflow (memory corruption in Vintage Digital and Clean Tape) |

Each change is marked `FRACTURE MODIFICATION` in the file.

**Licence of the overlay (owner's decision, 2026-12-18).** The overlay files in `src/engine/overlay/` are MIT, like
the upstream files they change: each keeps Émilie Gillet's copyright line and the MIT permission text unchanged, and
adds `SPDX-License-Identifier: MIT` and a line stating that the FRACTURE modifications (Copyright 2026 Shortwav Labs)
are under the same MIT terms. `beads/fracture_block_size.h`, FRACTURE's one-constant header that three of the patched
files include, stays AGPL-3.0-only for now (a separate owner decision, [LICENSING.md](LICENSING.md)), like everything
else of FRACTURE's own. `src/engine/beads_core.cpp`
asserts every `Item` size at compile time, so a compiler with another layout fails to
build instead of running.

**Evidence for the P1 portability changes** (macOS arm64, Apple clang 21, 2026-12-13):
`TestCoreMatchesOracle` stays bit-identical to the unmodified upstream in all 8
scenarios, including the two 12-bit media and 0xFF-filled memory; the 72 frozen P0
reference renders (`tests/fixtures/p0-reference.txt`) are unchanged. CI repeats the
oracle comparison on Linux (GCC). MSVC cannot build the unmodified upstream at all, so on
Windows the overlay is measured against the Linux oracle renders
([P1 plan](P1-PLAN.md), A3–A4). After the `delay_controller.cc` change, the engine tests
and all 72 P0 renders also run clean under AddressSanitizer and UndefinedBehaviorSanitizer
(`build-san`, macOS arm64), which first reported the division.

The modified copies live in `src/engine/overlay/` and shadow the vendored headers
(the overlay include directory comes first). The overlay directory is the complete
list of modified upstream files.

**Why.** `rng_state_` is the only mutable static in the processor's dependency
closure. With several plug-in instances in one host, it is shared, so one instance's
grain scheduling would perturb another's, and instances on different audio threads
would race on it (a data race, undefined behaviour).

**How.** `thread_local` removes the cross-thread race. Instances that share one audio
thread would still share that thread's state, so `BeadsCore` also gives each instance
its own state: it loads the instance's state into the RNG before every call into the
processor and saves it afterwards.

**Evidence** (`tests/engine_tests.cpp`):
- `TestCoreMatchesOracle`: the patched core is bit-identical to unmodified upstream
  in all 8 scenarios, covering all four qualities, mono, freeze/seed, delay mode and
  extreme feedback. The patch does not change the random sequence.
- `TestInstanceIsolation`: two instances, interleaved on one thread and run on two
  threads, each stay bit-identical to the oracle. A different seed changes the
  output, and a given seed repeats exactly.

**Build guard.** `beads_pristine` (unmodified, used only by the oracle) and
`beads_overlay` (used by the engine) are separate libraries. The oracle refuses to
compile against the patched header, and the engine refuses to compile without it.

**Residual.** The first touch of a `thread_local` on a new thread can allocate TLS
storage once per thread (dyld on macOS). It is bounded and does not recur on that
thread. Measured on macOS in P1 (C2): exactly one allocation on each new audio thread,
from `_tlv_get_addr` in `BeadsCore::Process`, then none. Linux and Windows: not
measured. Documented rather than fixed: removing it needs a larger change to upstream's
`Random` or platform-specific thread storage.

## 2. Build configuration (no source change)

- `-DTEST`: stmlib uses its portable C paths instead of ARM inline assembly
  (ssat/usat/vsqrt), as upstream's own desktop test makefile does.
- Warnings are silenced for vendored files only (`-w`).
- `ENABLE_HARDWARE_24K` is defined by upstream `processor.h` itself and kept, so
  Dirty Tape runs at 24 kHz and Clean Tape at 48 kHz I/O with a 24 kHz core, as on
  the hardware.

## 3. Firmware behaviour reproduced in FRACTURE code

Upstream's panel handling lives in the hardware firmware (`beads.cc`, `cv_reader`,
`ui.cc`), which is not compiled. FRACTURE transcribes the parts a plug-in needs. The
transcriptions keep upstream's MIT notices (`src/engine/pot_laws.h`, `src/engine/engine.cpp`).

| Behaviour | Upstream source | FRACTURE |
|---|---|---|
| Pot laws: normal; attenuverter for the four random amounts, ±1 with a small centre dead zone; detune for Pitch, ±24 st with detents at 0, 1, 3, 4, 7 and 12 | `cv_reader.h` | `pot_laws.h` |
| One-pole smoothing 0.05 per 4 kHz block on every pot; 0.001 hysteresis on Time | `cv_reader.cc` | `pot_laws.h`, `Controls` |
| Parameter fill with every CV input unpatched (`has_cv = false`, `cv = 0`), so the four random amounts behave as on an unpatched module | `beads.cc` | `Controls::Fill` |
| Mix pots: position × 1.005, clamped to [0, 1] | `beads.cc` | `Controls::Fill` |
| Seed button: LOCKED (continuous) by default; pressed is ON; released in gated mode is OFF; a hold of 4 s or more re-locks | `ui.cc` | `Controls::Fill`, editor |
| 4 kHz control block: processing quantum = native rate / 4000 frames | `beads.cc` | `BeadsCore` |
| Media change clears the delay memory | `processor.cc` (`Configure`) | unchanged, called by the engine |

The raw parameter values in the plug-in are pot positions in [0, 1]. The laws are
applied in the engine, never in the host parameter ranges, so automation and saved
state store what the panel shows.

## 4. Deliberate omissions and deviations

| Item | Hardware | FRACTURE P0 | Impact / plan |
|---|---|---|---|
| Input gain control (AGC) and per-media input soft clip (`gain_control.cc`) | Automatic gain by default (a long press of the media button), or a manual gain; the medium's limiting after it | P0: not built. **P1B: built** (`src/engine/input_stage.cpp`), at the native rate before the processor, as in `beads.cc`. AUTO GAIN on: the automatic gain, unclipped. Off: the lowest manual gain, exactly unity, then the medium's limiting: hard clip at full scale (Digital, Vintage Digital), dynamic soft clip (Clean Tape: only once the input peaks above about 0.68), soft clip (Dirty Tape: always, with its 0.05 bias) | With AUTO GAIN off, Digital, Vintage Digital and Clean Tape render the 72 P0 references bit-identically; Dirty Tape differs (residual about −21 dB re. P0), and disabling its soft clip in a diagnostic build restores all 72. Input above 0 dBFS is now clipped in every medium. The firmware switches gain mode within one block; FRACTURE crossfades over 50 ms. The firmware's other manual gain settings (2–255, up to 40×) are not exposed; manual calibration is on the roadmap |
| Assignable CV term in the mix computation | Adds CV to the selected mix pot | Absent (there are no CV inputs) | None without CV |
| CV inputs, normalization detection, calibration | Present | Not built | Not applicable to a plug-in |
| Settings and flash storage | Persist the panel state | Not built; the host saves state | — |
| Automatic wavetable synth when no input is patched | Present | Not built | Out of scope (PRD) |
| Output gate, monophonic mode | Configurable | Fixed off | — |
| Pot smoothing at start-up | Glides from 0 at power-on | Snapped to the current value at prepare | Avoids a start-up sweep |
| Captured buffer in saved state | Lost at power-off | Not saved; Freeze and Seed are released on restore | A restored session never opens frozen on an empty buffer |
| Variable-length arrays and packed bitfields in upstream code | Accepted by GCC/clang | Overlay patches (section 1) | Patched in P1 for MSVC |

## 5. Host integration (original FRACTURE code)

- **Rate bridge.** Each quality runs at its native rate (Digital 48 kHz, Vintage
  Digital 32 kHz, Clean Tape 48 kHz I/O, Dirty Tape 24 kHz). When the host rate
  equals the native rate the samples pass straight through. Otherwise a windowed-sinc
  resampler is used (Kaiser β = 8, 16 zero crossings, cutoff at 90 % of the lower
  Nyquist frequency).
- **Latency.** One constant latency per host rate, the maximum over all qualities,
  so switching quality never changes the reported latency. It is 85 samples at
  44.1 kHz, 92 at 48 kHz, 166 at 88.2 kHz and 180 at 96 kHz.
- **Mono input** is copied to both channels, since upstream's mono delay items store
  (L + R) / 2. Output is always stereo.
- **Quality and mono changes** are deferred while Freeze is on (a change clears the
  captured buffer, as on the hardware), then applied after a 5 ms fade-out.
- **Bypass** crossfades over 10 ms to the dry input, delayed by the latency.
- The audio thread does not allocate, lock or do I/O. All buffers are sized in
  `Prepare`. See [evidence/P0-verification.md](evidence/P0-verification.md) for the
  measurement and its known residuals.
