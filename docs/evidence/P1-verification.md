# P1 verification record (2026-12-13)

Scope: the P1 criteria in [P1-PLAN.md](../P1-PLAN.md), on branch `p1/qualification`,
stacked on `p0/beads-juce` (PR #1). The owner's audition of the candidate is recorded
first, apart from everything else; the rest is automated measurement, labelled where it
is an inference. A passing build or test is not a passing audition. The Freeze
investigation that followed the audition is in
[P1-freeze-investigation.md](P1-freeze-investigation.md).

## Owner audition of P1 (subjective)

Reported by the owner on 2026-12-13, after auditioning candidate 0.2.0-p1: the AU
installed at `~/Library/Audio/Plug-Ins/Components/FRACTURE.component`, whole-tree digest
`7798643588e6…`, the candidate's (installed and verified the same day; P0 kept aside,
byte-identical). The owner's words, not measured by any test:

| Item | Verdict |
|---|---|
| AUTO GAIN | Approved |
| Vintage Digital | "Sounds great" |
| Clean Tape | "Sounds great" |
| Dirty Tape | "Sounds particularly good because of its additional saturation. Preserve this character" |
| Freeze | Not what the owner expected (something like a freeze reverb); investigated separately |

Not reported on: Digital, and the host checks H1–H4 of the checklist.

### Final owner acceptance (2026-12-13)

Reported by the owner after auditioning 0.3.1-presets, which contains all of P1. Owner
decisions, not measurements:

| Item | Owner's verdict |
|---|---|
| AUTO GAIN | Approved |
| Quality modes | All four approved: Digital, Vintage Digital, Clean Tape, Dirty Tape |
| Dirty Tape saturation | Approved; it must be preserved |
| Freeze | Accepted as consistent with upstream Beads. That consistency is the [Freeze investigation](P1-freeze-investigation.md)'s finding (source reading and measurement, no hardware module compared), not a listening result |

Still not reported on: the host checks H1–H4 of the checklist.

## Summary

The full output of the local test run is in [ctest-P1.txt](ctest-P1.txt) (macOS arm64,
Release, source identical to the candidate's). Figures quoted below come from it unless
another source is named.

| Area | State |
|---|---|
| P0 baseline | Untouched: `auditions/p0-approved-20261213/` matches its recorded tree digests. For the audition the P0 AU was moved to `~/FRACTURE-P0-aside/` (tree `e0b82f88…`, verified) and the P1 candidate installed in its place |
| Digital (approved in P0) | Renders bit-identical to P0 at all six rates. Behaviour changes outside the renders: input above 0 dBFS is now hard-clipped (upstream), the tail reported to the host is 40 s, a second prepare renders as the first. **Owner decision needed on the clip** (B7) |
| Vintage Digital, Clean Tape | Renders bit-identical to P0. Owner audition: "sounds great" |
| Dirty Tape | Differs from P0 by design (upstream input soft clip, P1B): residual −21 dB, a DC offset and a −55 dBFS floor in silence. Owner audition: preserve its added saturation; the DC offset is still open |
| AUTO GAIN | Built, default off, bit-identical to the unmodified upstream gain stage, switches without a step. Approved by the owner |
| Cross-platform | Builds, tests and pluginval pass on macOS arm64, Linux x86-64 and Windows x86-64 in CI at `721c55a` and at `8e65505` (source identical to the candidate's) |
| Real time | No allocation in steady state; exactly one per new audio thread on macOS (documented); the slowest callback seen at 48 kHz / 64 took about 2.3 % of the period |
| Candidate | `0.2.0-p1`, AU and VST3, preserved and validated (auval, pluginval strictness 10). Not installed |

## Candidate 0.2.0-p1 (E1)

| | |
|---|---|
| Record | [ops/releases/0.2.0-p1/manifest.json](../../ops/releases/0.2.0-p1/manifest.json), class `audition` (manifest SHA-256 `8d01cb729e7c68173534f33bd77dfcdf9efd28e99a9af304b58e085a60015321`). The P0 record is unchanged |
| Source | `3954a5a`, clean tree. The manifest was written at `bc8c257`, which adds evidence only |
| Build | 2026-12-13 17:51:28–17:52:24Z, `build/`, Release, arm64, macOS deployment target 11.0, Apple clang 21.0.0, ad-hoc linker signature |
| Preserved at | `auditions/p1-candidate-20261213/` (not in Git; no independent backup, as for P0) |

| Bundle | Executable SHA-256 | Whole-tree digest ([listings](../../ops/releases/0.2.0-p1/)) |
|---|---|---|
| AU `FRACTURE.component`, version 0.2.0 | `a53a167b8d2197aa68a79617f98272177d83a72dbfeb68d1dc38e6830bcb32b6` | `7798643588e6698a7c9166d6b988e52f85f5095927f5409f501e1b53400a3f74` |
| VST3 `FRACTURE.vst3` | `d20e99731825d93eda8c9a7e9d47be110cc9d3e2fc4ce5146f5be7ee64b73a51` | `6c6baa6b040f92892471d2e62b60af30c3c4ec510ec70b823004fbb57342326c` |

Tree digests come from [scripts/tree-manifest.py](../../scripts/tree-manifest.py), which
reproduces the three P0 listings byte for byte from the preserved P0 bundles. There is
no Standalone in P1.

Validation of these bytes, on this machine:

| Check | Result | Log |
|---|---|---|
| auval `aufx Frct SwLb` | AU VALIDATION SUCCEEDED, version 0.2.0 | [auval-P1.txt](auval-P1.txt) |
| pluginval 1.0.4, strictness 10, AU | SUCCESS. One warning, "Current program is -1", also present in the P0 log | [pluginval-au-P1.txt](pluginval-au-P1.txt) |
| pluginval 1.0.4, strictness 10, VST3 | SUCCESS | [pluginval-vst3-P1.txt](pluginval-vst3-P1.txt) |

For auval and the AU pluginval run the candidate AU was installed, then the P0 AU was put
back and verified (tree `e0b82f88…`, auval reports version 0.1.0).

## E2: P1 compared with P0

### Renders

The 72 reference renders (3 settings cases × 4 media × 6 rates; mono plucked tones with
noise, from `tests/scenarios.h`, not a guitar) compared with the P0 digests
(`p0_reference`):

| Medium | Renders identical to P0 | Residual at 48 kHz |
|---|---|---|
| Digital | 18 of 18 | none |
| Vintage Digital | 18 of 18 | none |
| Clean Tape | 18 of 18 | none |
| Dirty Tape | 0 of 18, all listed as intended | −21.4 dB (defaults), −21.3 dB (busy), −21.1 dB (delay, freeze, seed) re. the P0 RMS; first difference at sample 310 |

These renders come from the engine harness (the host-rate engine the plug-in wraps), not
from the preserved bundles. The plug-in tests drive the same engine through the
`AudioProcessor`.

Dirty Tape levels, P0 against P1 (4 s renders at 48 kHz):

| Case | P0 RMS / peak | P1 RMS / peak | P1 mean |
|---|---|---|---|
| defaults | −22.8 / −11.5 dBFS | −23.5 / −12.7 dBFS | −1.85 × 10⁻³ (P0: +2.2 × 10⁻⁴) |
| busy | −24.8 / −2.7 dBFS | −25.5 / −3.7 dBFS | −1.56 × 10⁻³ |
| delay, freeze, seed | −24.5 / −13.1 dBFS | −25.2 / −14.4 dBFS | −1.82 × 10⁻³ |

P1 is about 0.7 dB quieter (RMS) and 1.2 dB lower in peak, with a negative DC offset. The
A/B files are not level-matched, deliberately. Listening files (32-bit float WAV, not in
Git) are in `auditions/p1-candidate-20261213/ab-dirty-tape/` as `<case>_dirty_P0.wav` and
`<case>_dirty_P1.wav`, converted without change from the `.f32` renders in
`auditions/p0-approved-20261213/renders/` and `auditions/p1-candidate-20261213/renders/`.

**Cause.** The firmware applies a soft clip to the Dirty Tape input,
`0.95 · SoftClip(x + 0.05) − 0.05`, in `gain_control.cc`. P0 had no input stage. With
that soft clip disabled in a diagnostic build (reverted), all 72 renders match P0. Its
value at zero is about −0.0025, so silence becomes a small negative input that the tape
model turns into a floor: −55 dBFS RMS on the output, constant over 40 s (see D1). This
is faithful to the firmware. Whether to keep it, add a DC blocker, or keep P0's Dirty Tape
input is an owner decision.

### Behaviour differences not covered by the renders

| Change | Medium | Since | Note |
|---|---|---|---|
| Input above 0 dBFS is clipped (hard clip at full scale in Digital and Vintage Digital; dynamic soft clip in Clean Tape once the input peaks above about 0.68, about −3.3 dBFS; soft clip always in Dirty Tape) | All | `902b082` (P1B) | Upstream behaviour with AUTO GAIN off. A guitar through an interface cannot exceed 0 dBFS; a preceding plug-in can. **Reported to the owner (B7)** |
| AUTO GAIN parameter, default off; appended last, so P0 automation and states keep their meaning | All | `902b082` | — |
| `getTailLengthSeconds`: 8 s → 40 s | All | `76b0c6e` | D1 |
| A second `prepareToPlay` resets the core, so two bounces of one session render identically | All | `76b0c6e` | D4. A fresh instance renders exactly as P0 |
| Editor: header now reads "Émilie Gillet"; status line names a P1 engineering build | — | `a8cd7ba` | D6 |
| Version 0.2.0 | — | `3954a5a` | So a host rescans instead of reusing the 0.1.0 entry |

### CPU (this machine, test process; not measured in a host)

| | Mean | p99 | Max |
|---|---|---|---|
| 48 kHz / 64 (period 1333 µs), Digital, 30 s with automation | 4.4 µs (0.3 %) | 6.5 µs | 30.6 µs (2.3 %) |
| 48 kHz / 32 (period 667 µs) | 2.1 µs (0.3 %) | 3.2 µs | 20.7 µs (3.1 %) |
| Worst media change, 48 kHz / 64 (clears the delay memory) | | | 20.1 µs (1.5 %); 20.5 µs with caches flushed |
| Worst media change, 48 kHz / 32 | | | 16.0 µs (2.4 %); 22.8 µs (3.4 %) with caches flushed |

Figures from the run in [ctest-P1.txt](ctest-P1.txt). Maxima vary between runs: across the runs
made on this machine the largest single callback at 48 kHz / 64 ranged from about 21 to
31 µs (1.6 to 2.3 % of the period), with or without a media change. P0 recorded no comparable figure.

## P1A: cross-platform

### CI runs

| Run | Commit | macOS arm64 | Linux x86-64 | Windows x86-64 |
|---|---|---|---|---|
| 49137836554 | `721c55a` | pass | pass | pass |
| 49139783030 | `6972938` | pass | **fail**: `p0_reference` (x86 Dirty Tape digests not yet pinned) and `engine_tests` (see correction below) | skipped (needs Linux) |
| 49140585611 | `29658d1` | pass | **fail**: `engine_tests` | skipped |
| 49141862036, 49142706871 | `df42647`, `a8cd7ba` | cancelled by the next push | | |
| 49143606371 | `8e65505` (source identical to the candidate's) | pass: 5 of 5 suites, auval, pluginval AU and VST3 | pass: 5 of 5, pluginval VST3, glibc 2.35 | pass: 4 of 4 suites (MSVC builds no oracle), pluginval VST3 |

**Correction.** At run 49139783030 I first reported that Linux failed "as expected" on the
unpinned x86-64 Dirty Tape digests. That was incomplete: `engine_tests` failed too, in
that run and in 49140585611, on "random max dirty: silent". The qualification case ran
8 s, less than the 32 s Dirty Tape buffer; with the randomizers at maximum some seeds read
only the still-empty buffer. A local seed sweep (arm64) found 5 of 40 seeds silent after
8 s and none after 40 s. `df42647` runs that case for 40 s and judges the last 8 s; it
passed on all three platforms in run 49143606371.

At `8e65505` the 72 render digests are identical between Linux and Windows, and between
macOS CI (clang 17) and the local build (clang 21). On both x86-64 platforms 54 renders
match the x86-64 P0 reference and the 18 Dirty Tape renders match their pinned P1B
digests. On Linux and Windows the rate-bridge figures (response, pitch, drift, spurs)
equal the arm64 ones to the printed precision. CI's callback times (shared virtual
machines, report only): Linux worst media change 74.6 µs (5.6 % of the period at
48 kHz / 64).

| ID | Evidence |
|---|---|
| A1 | CI builds from a fresh checkout with submodules: AU and VST3 on macOS 15 arm64 (Apple clang 17), VST3 on Linux (Ubuntu 22.04 container, GCC 11, glibc 2.35 baseline) and Windows Server 2025 (MSVC 19.52, Visual Studio 18) |
| A2 | Portability patches are in the overlay and listed in [UPSTREAM-MODIFICATIONS.md](../UPSTREAM-MODIFICATIONS.md) §1 (VLAs, zero-size arrays, 12-bit packing, division by zero in the delay controller). The overlay core is bit-identical to the unmodified upstream in the 8 oracle scenarios on macOS and Linux |
| A3 | All tests run on all three platforms. MSVC cannot build the unmodified upstream (VLAs, packed bitfields): Windows measures its core against Linux's oracle renders (`FRACTURE_FOREIGN_ORACLE`), not as a bit-exact gate. At `721c55a` and `8e65505` all 8 scenarios were identical. The unmodified gain stage (B2) is not built with MSVC either, so B2 runs on macOS and Linux only |
| A4 | See [Residuals between platforms](#residuals-between-platforms) |
| A5 | The `malloc_logger` checks are macOS-only, and also off under sanitizers; elsewhere they print "NOT MEASURED" |
| A6 | pluginval 1.0.4, pinned by SHA-256 per platform in the workflow, strictness 10: VST3 passed on all three, AU on macOS; auval passed on macOS (at `721c55a` and `8e65505`) |
| A7 | Test and validation steps run after a failure (`success() \|\| failure()`); `p0_reference` exits 3, a failure, when it cannot compare. A skipped Windows job is reported here as not run, never as a pass |

### Residuals between platforms

Within a platform, renders are bit-identical across block sizes and runs (C1). Between
platforms (CI run 49137836554, the 72 P0 renders):

| Comparison | Result |
|---|---|
| macOS CI (clang 17) vs local P0 reference (clang 21) | 72 of 72 identical |
| Linux GCC 11 vs Windows MSVC 19.52 | 72 of 72 identical |
| x86-64 vs arm64 | 72 of 72 differ |

x86-64 against arm64 at 48 kHz: the first difference is at samples 184–315. The defaults
and delay cases differ by −60 to −66 dB re. the signal, except Vintage Digital's defaults
at −34.6 dB; the busy cases (randomizers active) decorrelate: their residual is +0.7 to
+3.6 dB, the level of two unrelated signals.

**Explanation (partly verified).** arm64 clang contracts `a * b + c` into fused
multiply-adds by default; the x86-64 builds do not. Rebuilt with `-ffp-contract=off`
(a diagnostic build, not kept), arm64 matches x86-64 in 24 of 72 renders. The other 48
still differ, later and smaller (defaults Digital −145 dB from sample 176323, Vintage
−162 dB from sample 334816); only the busy cases, from sample 35538, grow to
decorrelation. The cause of that remainder is not established; differences in the math
library are a candidate, not verified. Granular processing with random grain scheduling
amplifies any difference, so bit-identity across architectures is not achievable without
changing the DSP. Each architecture therefore has its own reference file
(`tests/fixtures/p0-reference.txt`, `p0-reference-x86_64.txt`), and P1B's Dirty Tape
digests are pinned for both. Pinned from Linux, the x86-64 Dirty Tape digests also
match on Windows (run 49143606371).

## P1B: AUTO GAIN and input conditioning

| ID | Evidence |
|---|---|
| B1 | AUTO GAIN off: Digital, Vintage Digital and Clean Tape match all P0 digests; Dirty Tape's 18 renders differ, attributed to the upstream soft clip by a diagnostic build (above) |
| B2 | Overlay `GainControl` against the unmodified upstream, 24-bit-representable input, firmware block sizes, at 48, 32 and 24 kHz, soft-clip modes 0, 1 and 2, automatic and manual: 18 of 18 bit-identical. Exception, outside that stimulus: −0.0 stays −0.0 (the codec path makes it +0.0) |
| B3 | −40 dBFS sine: gain 1.80 at 0.5 s (learning), the 40× ceiling by 3 s. −3 dBFS: 1.275 after learning (0.9 / peak). −20 dBFS: learned 9.03; after 30 s of a −80 dBFS floor 12.12 (noise is raised in pauses). A −1 dBFS transient on −20 dBFS: 9.03 → 3.50, back to 3.53 by 5 s. Dynamic picking (−30 / −6 dBFS every 250 ms): 1.83 to 18.06. A chord decaying 24 dB over 4 s: 3.61 → 3.70 (the slow release does not pull the tail up). **A −6 dBFS pluck after 30 s of silence: output peak +15.6 dBFS in the first 100 ms, unclipped** (upstream: the automatic path has no clip) |
| B4 | Through the engine, every medium: the gain trajectory at 44.1 and 48 kHz differs by at most 0.00 % |
| B5 | On → off: 8.91 → 1.00 over 50 ms; off → on: 1.12 → 9.03 over 50 ms; both monotonic; the largest sample step 0.0260, equal to the steady signal's at the larger gain |
| B6 | State round trip; a P0 state restores with AUTO GAIN off; automation from the audio thread: 0 allocations in 3600 callbacks, editor open and closed |
| B7 | Digital renders unchanged. Input above 0 dBFS is now clipped: reported here for the owner's decision. No other change to Digital's sound |
| B8 | 48 kHz, wet, RMS of the last 8 s (ctest log): every medium is finite, bounded and not silent for granular, reverse, delay, Freeze, gated Seed, randomizers at minimum and maximum, and AUTO GAIN; 30 s at feedback and reverb maximum with every randomizer stays bounded |

Also measured: with AUTO GAIN on, the dry path is boosted too (as in the firmware), so
with a learned gain of, say, 9× the dry signal at Mix 0 is about +17 dB above bypass.

## P1C: real-time behaviour

| ID | Evidence |
|---|---|
| C1 | 6 rates (44.1 to 192 kHz) × 4 media × blocks of 1024, 32, 1, 0–37 and random 0–2047 (zero-length included): identical output for every pattern, finite, no FIFO errors. Latency is constant per rate: 85, 92, 166, 180, 327, 355 samples |
| C2 | Counted from the first callback (macOS): exactly 1 allocation on each new audio thread (cold start, a new thread for the same instance, after a repeated prepare), then none. Its stack is the first touch of the `thread_local` RNG (`_tlv_get_addr` from `BeadsCore::Process`): dyld allocates a thread's TLS block lazily. **Documented, not fixed**: a fix needs either a larger change to upstream's `Random` or platform-specific TLS. Linux and Windows: not measured |
| C3 | Worst media-change callback 20.1 µs at 48 kHz / 64 (1.5 % of the period; 20.5 µs with caches flushed) and 22.8 µs at / 32 with caches flushed (3.4 %), far below the 25 % threshold: no change made |
| C4 | Below |
| C5 | Two instances on two audio threads with automation and state saves from a third: each output equals its solo render. ASan + UBSan and TSan: see [Sanitizers](#sanitizers) |
| C6 | 48 kHz / 64: mean 4.4 µs, max 30.6 µs (table above). In the test process, not a host |

**C4, resampling.** Digital through the 48 kHz bridge, at Mix 0 (output = 0.75 × input):
response within ±0.001 dB to 75 % of the lower Nyquist frequency (16.5 kHz at 44.1 kHz,
18 kHz above), −0.71 dB at 18 kHz and −14.1 dB at 20 kHz at 44.1 kHz (the filter cuts at
90 % of Nyquist, by design); 1 kHz pitch error 0.000000 cent at every rate. The 32 kHz
(Vintage) and 24 kHz (Dirty Tape) bridges through the resamplers alone: response within
+0.025 dB to 75 % of the native Nyquist frequency, pitch error 0.000000 cent, at all six
rates. Spurs: aliases folded back at −82.8 to −102.8 dB, images at −79.6 to −86.4 dB.
Drift: 10 minutes at 44.1 kHz through the engine in random blocks 0–1023: the delay moved
0.000000 samples, no FIFO errors. Drift was measured only there. **Inference** for the
other media and rates: the resampler's phase is a double accumulator renormalized every
output sample, so its error grows by at most about one rounding (about 2 × 10⁻¹⁶ input
samples) per output, under 10⁻⁶ samples per day. Bypass is sample-aligned to the reported
latency at all six rates. The test limits are regression guards set from these
measurements, not specifications.

### Sanitizers

At `8e65505` (source identical to the candidate's), `build-san/`, RelWithDebInfo, Apple
clang 21, all 5 suites, including the two-instance stress test:

| Sanitizer | Flags | Result |
|---|---|---|
| ThreadSanitizer | `-fsanitize=thread` | 5 of 5 pass, no report (a report makes the process exit 66, failing the test) |
| AddressSanitizer + UndefinedBehaviorSanitizer | `-fsanitize=address,undefined -fno-sanitize-recover=all` | 5 of 5 pass, no report (any report aborts) |

LeakSanitizer is not available on macOS arm64 and did not run. Under the sanitizers the
allocation counters are off (their allocators bypass `malloc_logger`) and callback times
are not meaningful. These runs are separate from the real-time measurements.

## P1D: host behaviour

| ID | Evidence |
|---|---|
| D1 | Seconds until the output falls below −90 dBFS RMS after the input stops (60 s observed), table below. The host is told 40 s, the longest decaying tail measured (37.3 s, feedback and reverb at maximum in Dirty Tape with its soft clip disabled), rounded up. Delay mode at feedback 0.9 or more and a held Freeze sound past 60 s; no infinite tail is claimed. Since P1B, Dirty Tape never falls below −90 dBFS: its floor is −55 dBFS RMS, DC −1.76 × 10⁻³, constant over 40 s |
| D2 | Mix 0, Digital and Clean Tape: output = 0.75 × input (−2.50 dB), the resampling error 85 to 139 dB below it. Vintage Digital's dry path is band-limited by its 32 kHz bridge (error −67 dB); Dirty Tape's passes through its wow and flutter (−0.85 dB). So engaging bypass at Mix 0 raises the level by about 2.5 dB. Upstream kept. With AUTO GAIN on the difference is larger (B, above) |
| D3 | Mono → mono is unsupported: the plug-in accepts mono or stereo in, always stereo out; mono out is refused (`plugin_tests`) |
| D4 | Seed under automation, presses every 0.5 s: identical across runs, with 48-frame blocks, and after a second prepare, in all three modes (gated grains, continuous grains, delay taps). A press lands in the host block where the parameter changed, so with 1024-frame blocks gated grains and taps move by up to 21 ms. In continuous mode presses have no effect, as on the hardware. Before `76b0c6e` a second prepare changed the output (random state and reverb memory kept) |
| D5 | Parameter IDs and the AU order are frozen by a test against the P0 list; AUTO GAIN is the 18th, last. Two instances keep separate settings. The state is 779 bytes and identical before and after recording 3.2 s: captured audio is not saved |
| D6 | Header "granular texture \| based on Beads DSP by Émilie Gillet (MIT) \| temporary editor", checked on the rendered editor snapshot; status line "P1 engineering build: Digital approved in P0; the other media await audition" |
| D7 | Untested here: save and reopen in a real host, silence suspension, offline bounce, tail truncation. They are on the audition checklist |

| Tail (s) | Digital | Vintage | Clean | Dirty |
|---|---|---|---|---|
| Default preset | 2.5 | 7.4 | 11.9 | > 60 |
| Reverb max | 10.8 | 32.5 | 19.4 | > 60 |
| Feedback 0.9 | 4.3 | 7.5 | 12.1 | > 60 |
| Feedback and reverb max | 10.7 | 32.6 | 20.0 | > 60 |
| Delay mode, feedback 0.9 or max | > 60 | > 60 | > 60 | > 60 |
| Freeze held, after 40 s of input | > 60 | > 60 | > 60 | > 60 |

**Correction (Freeze).** The first version of this test froze after only 5 s of input and
measured a held Freeze falling silent after 2.5 s in Vintage Digital and 1.2 s in Clean
Tape. With 40 s of input, enough to fill every medium's buffer, Freeze sustains past 60 s
in all four media; the test now does that. Inference, not verified: after 5 s the frozen
grains in those media read a part of the buffer that the input had not yet reached. On
the guitar, freezing soon after loading the plug-in or changing the medium may therefore
hold little sound. In Dirty Tape the −55 dBFS floor alone keeps the output above −90 dBFS.

## Not established

- The audition covered the items above; Digital and the host checks H1–H4 were not reported on.
- The Windows and Linux VST3s have only been loaded by pluginval and the tests, never in
  a DAW.
- The first-callback allocation on Linux and Windows; CPU in a real host.
- Drift outside Digital at 44.1 kHz (an inference covers it, above).
- The cause of the arm64 / x86-64 differences that remain without fused multiply-add.
- No independent backup of `auditions/` (P0 and P1).

## Owner decisions

1. Merge authorization for PR #1 (`p0/beads-juce`, head `587e363`).
2. The outbound licence: AGPL-3.0-only is proposed, not yet confirmed.
3. Dirty Tape's input soft clip: **after the audition the owner said Dirty Tape "sounds
   particularly good because of its additional saturation. Preserve this character."**
   It stays as auditioned; no return to P0. Still open: whether to remove the clip's DC
   offset (the −55 dBFS floor in silence) while keeping its saturation. Unless the owner
   decides otherwise, the default is to leave the offset as auditioned.
4. Input clipping above 0 dBFS in Digital (B7): keep upstream, or pass Digital's input
   unclipped as P0 did.
5. AUTO GAIN: **"approved" by the owner after the audition.** It stays as auditioned.
   The owner did not comment specifically on its gain after silence or on the dry path.
6. The +2.5 dB level change on bypass at Mix 0 (upstream kept).
