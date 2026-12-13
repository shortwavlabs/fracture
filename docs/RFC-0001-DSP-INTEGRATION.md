# RFC 0001 — preserve the engine, replace the hardware boundary
Date: 2026-12-13 • P0 and P1 implemented and approved by the owner on 2026-12-13 (see [UPSTREAM-MODIFICATIONS](UPSTREAM-MODIFICATIONS.md), [P0 evidence](evidence/P0-verification.md) and [P1 evidence](evidence/P1-verification.md)); P1 revision below

## Revision for P1 (2026-12-13)
- **Platforms:** macOS arm64 AU and VST3, Windows x86-64 VST3, Linux x86-64 VST3. No Standalone in production targets; the approved P0 Standalone stays in the preserved baseline only.
- **Portability patches** go in the existing overlay, never into the pinned upstream tree, each with bit-identical evidence against the pristine oracle (for example the `processor.cc` VLAs, which MSVC rejects). Each platform's engine is compared with the oracle built in the same job; a cross-platform floating-point difference is measured and explained, not assumed.
- **AUTO GAIN:** vendor the upstream gain-control sources byte-identical (extending the pinned closure and its checksums) rather than transcribing them; default off. With AUTO GAIN off, renders must stay bit-identical to the frozen P0 reference (`tests/fixtures/p0-reference.txt`).
- **Rates:** 44.1, 48, 88.2, 96, 176.4 and 192 kHz, each qualified per quality.
- The original proposal below is kept as written.

## Evidence available now
Direct inspection of [upstream README](https://github.com/pichenettes/eurorack/blob/master/README.md), [processor.h](https://github.com/pichenettes/eurorack/blob/master/beads/dsp/processor.h), [processor.cc](https://github.com/pichenettes/eurorack/blob/master/beads/dsp/processor.cc), [beads.cc](https://github.com/pichenettes/eurorack/blob/master/beads/beads.cc), [cv_reader.h](https://github.com/pichenettes/eurorack/blob/master/beads/cv_reader.h) and [desktop test](https://github.com/pichenettes/eurorack/blob/master/beads/test/beads_test.cc) confirms a discrete FX processor and desktop examples. README says desktop builds were made; original hardware firmware build/run is not verified by its author. No local compile or comparison has been performed for FRACTURE.
Official [manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/beads/manual/) and [specification](https://pichenettes.github.io/mutable-instruments-documentation/modules/beads/) describe expected musical behavior. Audit the exact pinned sources; the links above are discovery links, not immutable evidence.

## Architecture
Host audio/MIDI -> JUCE processor (APVTS, bus validation, lifecycle, transport) -> bounded streaming rate adapter -> plain C++ BeadsAdapter -> upstream beads::Processor -> rate adapter/output routing -> host.
The editor only communicates through host parameters/gesture events. No audio thread access to editor, web view, file I/O, locks or heap allocation. Use CMake, pinned JUCE (prefer existing qualified 9.0.3 if available and its license verified), macOS arm64 first; reuse legitimate shared templates, not private project artifacts.

Proposed layout:
- third_party/eurorack: pinned source checkout/submodule and exact recursive stmlib revision, or audited minimal vendor snapshot.
- src/dsp: adapter, control laws, rate bridge, instance-local state.
- src/plugin: JUCE processor/editor/parameters.
- tests: direct upstream oracle CLI, adapter comparison and integration tests.
- docs/evidence: manifest, commands, concise results and limitations. Keep build/audio outputs local ignored by git.

## Fast port
1. Pin upstream and stmlib commit SHAs, enumerate consumed sources/resources/license notices. Build relevant desktop fixtures with portable stmlib definitions; use generated sine/impulse/chirp/own guitar DI, not upstream demo recordings. Avoid hardware drivers/flash/bootloader, firmware binaries, CAD, synth resources unless required by audited dependency. Use existing upstream tests as examples, not as proof of parity.
2. Integrate beads::Processor::Init/Configure/Process; give each instance zeroed, correctly aligned and sized storage. Desktop test mirrors 512 KiB and 256 KiB delay buffers plus 32768 uint16 reverb samples; inspect pointer/sentinel contract before allocating. Check Init/Configure/reset behavior and all uninitialized state using sanitizers. Match upstream fixed small blocks (test uses 12 at 48 kHz), inspect firmware codec block sizes for each media. Upstream C++ uses VLAs in processor.cc; constrain blocks and replace VLAs with fixed bounded/allocated-before-prepare buffers where needed for MSVC. Audit compile macros, DSP approximations, packing/alignment and portability.
3. Map pot laws from cv_reader.h and firmware; initialize every field. For time/size/shape/pitch set has_cv=false, cv=0, preserve attenuverter mapping. Set density.cv=0 and mix.output_gate=false. Feed inactive Seed CV flags, map internal button states LOCKED/ON/OFF; pass Freeze and button events at the DSP cadence. Do not repurpose the right channel for gates. No normalize/patch detection or automatic synth mode: select mono explicitly from the audio bus. Preserve taps and size-endpoint transitions.
4. Audit stmlib RNG for static/shared state. Make instances independent and render tests seedable without changing musical distribution; no global reset from an instance. Document any such patch with before/after tests and maintain upstream headers. Verify identical seeded renders for single instance, independent parallel instances, and no cross-talk.
5. Preserve upstream feedback, quality, limiter, reverb and mix signal flow; do not bypass output conditioning or apply another mix. Fixed input gain first, test full-scale and nominal guitar input. Bypass should transition safely with the reported latency. Explicitly handle sample-rate changes and state restoration, no realtime file access.

## Rate model (important)
Do not assume that all modes run at 48 kHz or that clean tape's external processing rate is 24 kHz. In the inspected processor.h with ENABLE_HARDWARE_24K defined:

| Media | Processor input/output cadence | Granular core rate | Internal ratio |
|---|---:|---:|---:|
| MEDIA_DIGITAL | 48000 | 48000 | 1 |
| MEDIA_VINTAGE_DIGITAL | 32000 | 32000 | 1 |
| MEDIA_CLEAN_TAPE | 48000 | 24000 | 2 |
| MEDIA_DIRTY_TAPE | 24000 | 24000 | 1 |

Re-check these against pinned files. Keeping hardware-24k code path initially is a proposal; alternative compile path changes dirty-tape coloration and requires separate evidence. Clean tape's dry path is already full-rate relative to its host-facing processor. Configure(media, mono) resets parts of state. Do not switch rate/configuration while frozen; defer until unfreeze and report pending state. For release, preallocate streaming FIFOs and resampler resources, use antialiasing and persistent phase, no audio-thread reallocation or uncontrolled configuration/reset spikes; select a justified bounded fade/reset policy. Upstream native 48 kHz direct path should not need SRC. Resample host I/O to/from each selected processor cadence (44.1/48 first, 88.2/96/176.4/192 release); report latency from complete wrapper and test correctly aligned bypass. Fixed-quantum processing must tolerate arbitrary host callback sizes/zero blocks and transport resets, not drop samples or grow a queue over time. Test all supported rates/modes independently. Never run a 32 kHz engine at 48 kHz and call it faithful.

## Evidence and pass criteria
- Oracle = unmodified upstream at its own cadence, deterministic input/control events and random seed where possible. Compare adapter at same rate with same seed and setup; exact or close numeric match expected, justify deviations with measured max/RMS residual and audible comparison; do not tune the engine to hide mismatches.
- At host boundary test finite output, input/output energy, no unexpected clipping in nominal material, pitch/time behavior, matching wet/dry path, Freeze after capture and unfreeze, Seed gated/continuous, delay mode, feedback extremes, long runs (bounded memory/queues), block-size equivalence, two independent instances, state roundtrip, latency.
- Parameter extremes and quality changes get sanitizer/offline tests. Use synthetic signals + permissioned guitar recordings, log versions, commands and expected/actual results. Native-rate oracle and resampled wrapper tests are separate claims.
- Today: pass audible P0 in ROADMAP; release: expanded host validation and human audition. A maturity claim about original DSP is not a validation result for the port.

## Non-goals
No reimplementation, different granular algorithm, oversampling experiment, circuit model, UI asset pipeline, Daisy firmware, general modular host, or large parameter sweeps today.
