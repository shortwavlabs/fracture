# FRACTURE P1: plan and acceptance criteria

Written 2026-12-13, before any P1 result. The criteria below are frozen. Changing one
needs a dated amendment in this file, giving the reason; earlier verdicts stand.

## Baseline

- **Approved sound:** P0, auditioned and approved by the owner on 2026-12-13
  ([evidence](evidence/P0-verification.md)). The bytes are preserved locally and
  recorded in [ops/releases/0.1.0-p0](../ops/releases/0.1.0-p0/manifest.json).
- **Machine-checkable reference:**
  - [tests/fixtures/p0-reference.txt](../tests/fixtures/p0-reference.txt): 72 digests
    of host-rate engine renders (3 cases × 4 media × 6 host rates, 64-frame blocks),
    written from code identical to the approved build. Exact for `macos-arm64-clang21`.
  - [tests/fixtures/p0-state.bin](../tests/fixtures/p0-state.bin): a state saved by the
    P0 processor.
- **Unchanged-sound gate:** a P1 change that is not meant to alter the sound must keep
  `p0_reference` passing. A change that is meant to alter it is listed, measured
  against the P0 renders, and, for Digital, approved by the owner after an A/B.

## Decisions taken in this plan

1. **Formats:** AU and VST3 on macOS; VST3 on Windows and Linux. No Standalone target.
2. **Portability patches** go in `src/engine/overlay/`. `third_party/eurorack` stays
   byte-identical, as `SHA256SUMS` records.
3. **AUTO GAIN follows the firmware's topology** (`beads/beads.cc`, `gain_control.cc` at
   the pinned revision):
   - **Placement:** at the native rate, once per quantum, before `beads::Processor`. It
     therefore does not depend on the host rate.
   - **ON:** the firmware's automatic path (gain setting 0): a 1 s ignore phase, then
     a 5 s learning phase, then slow tracking. The gain range is 1–40×, and this path
     applies no clipping.
   - **OFF:** the firmware's manual path at its lowest setting. The firmware computes
     this gain as 1 + 39/255⁴, which rounds to exactly 1.0f. The path then applies the
     upstream per-media limiting:

     | Medium | Limiting with AUTO GAIN off |
     |---|---|
     | Digital, Vintage Digital | Hard clip at ±1 |
     | Clean Tape | Dynamic soft clip, depending on the level |
     | Dirty Tape | Soft clip |

     This limiting is the "per-media input saturation". Upstream applies it only in
     manual mode, and FRACTURE keeps that.
   - **Consequence:** with AUTO GAIN off, Digital should stay bit-identical to P0 below
     0 dBFS. Clean Tape and Dirty Tape will differ from P0, by the amount of the
     upstream limiting. Those differences are measured, not hidden.
   - **Sources:** the upstream gain-control files are vendored byte-identical. FRACTURE
     compiles an overlay adaptation of them. Its only changes are float input (there is
     no 32-bit codec conversion) and a click-free switch: both paths run, and a toggle
     crossfades between them. The adaptation is verified against the pristine file.
   - **Toggling ON** restarts the learning phase, as the firmware's long press does.
4. **AUTO GAIN parameter:** `autoGain`, boolean, default off, automatable, and appended
   after the existing parameters. A P0 state restores with AUTO GAIN off.
5. **Manual input calibration** (a level set-up as in earlier Shortwav Labs designs) is roadmap only.

## Acceptance criteria

### P1A: cross-platform

| ID | Criterion |
|---|---|
| A1 | CMake builds AU and VST3 on macOS arm64, and VST3 on Windows x86-64 (MSVC) and Linux x86-64, from a fresh clone with submodules. The CI checkout is the fresh-clone evidence |
| A2 | The VLA replacement and any other portability patch is in the overlay. The overlay core is bit-identical to the pristine oracle in every existing oracle scenario, on every platform where the pristine oracle builds |
| A3 | The oracle and engine tests run on all three platforms in CI. Where the pristine oracle cannot build (MSVC and its VLAs), the record says so, and the overlay is compared with the pristine oracle on the other two platforms |
| A4 | Every residual between the platforms, and between each platform and the macOS P0 reference, is measured and reported (peak, RMS in dB) and explained. Within one platform the comparison is bit-identical, or a tolerance is justified in writing |
| A5 | The plug-in tests are portable. The `malloc_logger` allocation check stays macOS-only and is labelled as such |
| A6 | pluginval at strictness 10 passes for VST3 on all three platforms, with a pinned version and checksum. auval passes on macOS |
| A7 | A check that does not run fails the job. A platform whose checks have not all passed is reported as unsupported |

### P1B: AUTO GAIN and input conditioning

| ID | Criterion |
|---|---|
| B1 | With AUTO GAIN off, `p0_reference` digests match for Digital and Vintage Digital. Clean Tape and Dirty Tape differences are measured against the P0 renders and attributed to the upstream limiting, by disabling it in a diagnostic build |
| B2 | Each gain path is bit-identical to the pristine upstream `GainControl`, fed the same 24-bit-representable input and the same block sizes, for all three soft-clipping modes, in both the automatic and the manual path |
| B3 | Behaviour cases rendered and reported: quiet input (−40 dBFS), loud input (−3 dBFS), dynamic picking, sustained chords, 30 s of silence and then input, gain recovery after a transient, and noise gain in pauses. Measured against the upstream time constants (learning 1 + 5 s; attack 0.1 s, recovery 0.5 s while learning; attack 0.2 s, recovery 2 s or 100 s afterwards) and the 40× ceiling |
| B4 | All four media at 44.1 and 48 kHz host rates (the gain stage runs at the native rate). The gain trajectory is the same at both host rates, to within the resampler's settling |
| B5 | Toggling at runtime causes no step: the gain moves monotonically for at least 50 ms. Each output sample-to-sample difference stays within that of the same signal at the larger steady-state gain |
| B6 | The `autoGain` state round-trips. A P0 state restores with it off. Automation from the audio thread allocates nothing (macOS check) |
| B7 | Any material change to the approved Digital mode is brought to the owner as an A/B before it ships. Clipping above 0 dBFS is reported to the owner either way |
| B8 | Qualification renders for all four media, delay mode, reverse playback, Freeze, Seed (gated and continuous) and the four randomizers at both extremes, at 48 kHz: finite, bounded, no runaway, and not silent where sound is expected |

### P1C: rates, real time, resampling, CPU

| ID | Criterion |
|---|---|
| C1 | Every medium works at 44.1, 48, 88.2, 96, 176.4 and 192 kHz, with blocks of 32 to 1024, irregular blocks and zero-length callbacks: finite output, no FIFO errors, and constant reported latency |
| C2 | Allocations are counted from the very first callback, including cold start, repeated prepare and a change of audio thread. The first-use allocation of the `thread_local` RNG is investigated, and fixed or documented |
| C3 | The worst-case callback time of a quality switch (the clear of about 1.5 MB) is measured at 48 kHz with 32- and 64-sample blocks. If it exceeds 25 % of the block period, it is replaced by a narrowly scoped alternative, verified to leave the sound unchanged (`p0_reference`) |
| C4 | For every medium and rate, the resampled path is measured for pitch (sine, error under 0.1 cent), alias rejection, frequency response, latency, and drift over 10 minutes (none). Bypass is sample-aligned to the reported latency |
| C5 | Multiple instances, editor plus automation during processing, and ThreadSanitizer and AddressSanitizer stress runs are clean. These runs are separate from the real-time measurements |
| C6 | Peak and mean callback time at 48 kHz / 64 samples on this machine are reported |

### P1D: host behaviour

| ID | Criterion |
|---|---|
| D1 | The tail is measured for Freeze, feedback, delay and reverb. `getTailLengthSeconds` is set from the measurement. No claim is made about an infinite tail without a demonstration |
| D2 | The dry gain is separated from resampling error, and the level change on engaging bypass is measured. Upstream behaviour is kept unless an adaptation is approved |
| D3 | Mono→mono is either implemented with a defined, verified stereo→mono downmix, or documented as unsupported |
| D4 | Seed and Seed mode behave deterministically under automation and as documented, including tap tempo and momentary versus continuous grains |
| D5 | Parameter IDs and order are unchanged. Multiple instances keep separate settings. Captured audio is documented as not part of the state |
| D6 | The editor header has no encoding errors and its labels are accurate |
| D7 | Host-only checks are on the owner's audition checklist or recorded as untested, never inferred from pluginval: save and reopen in a real host, silence suspension, offline bounce and tail truncation |

### P1E: candidate and report

| ID | Criterion |
|---|---|
| E1 | A new macOS audition candidate with a release-governance manifest. The P0 bundles stay untouched |
| E2 | A comparison report covering P0 versus P1 Digital (listing intended differences), all four media, CPU and worst-case callback time, rates, cross-platform and plug-in validation results, and limitations |
| E3 | A guitar audition checklist covering clean arpeggios, reverse grains, octave textures, Freeze and sustained chords, high feedback and reverb, randomization extremes, all four media, delay mode, AUTO GAIN, bypass, quality changes, and the host-only checks from D7 |

## Order of work

1. P1A: these changes are portability only, so `p0_reference` must keep passing.
2. P1B.
3. P1C.
4. P1D.
5. P1E.

The PR stays reviewable. Each change of sound is its own commit, with its
measurement.

## Resources

- **Local storage:** the existing `build/` tree is reused. At most one more persistent
  build tree, for the sanitizer builds. The whole project stays under its 10 GB
  storage budget.
- **CI:** GitHub-hosted standard runners on a public repository, which are not billed.
  Three jobs per push; each is expected to take 15–30 minutes, dominated by JUCE. CI
  uploads logs only, never plug-in binaries, until the outbound licence is confirmed.
- **Network:** only official sources: GitHub (upstream sources, pluginval releases)
  and the platforms' package managers on CI runners.

## Owner decisions outstanding

**Update, 2026-12-13 (consolidation).** P1 is complete and approved by the owner
([P1-verification.md](evidence/P1-verification.md#final-owner-acceptance-2026-12-13)). Of
the decisions below: merging PRs #1–#3 was authorized; the outbound licence is still
unconfirmed; a verified local archive exists on the same disk, and the owner accepted
that risk for this milestone, so an independent off-device backup is still open. The
list is kept as written.

- Merge authorization for PR #1 (head `587e363`).
- Explicit confirmation of the outbound licence: AGPL-3.0-only is recommended.
- An A/B approval, if B7 triggers.
- An independent backup of the preserved P0 bundles. There is no backup volume on this
  machine.
