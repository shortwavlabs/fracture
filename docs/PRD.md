# FRACTURE — product requirements
Status: accepted direction • P0, P1 and the ten factory presets approved by the owner's audition 2026-12-13 ([roadmap](ROADMAP.md)) • revised 2026-12-13

## Purpose
Make a musical, immediate granular guitar effect from the public Beads engine. Keep the panel's musical vocabulary while adapting its connections and interaction to a pedal. Free source and binaries; no account, activation, telemetry or network requirement.

## Platforms and formats (revised 2026-12-13)
| Platform | Formats |
|---|---|
| macOS, Apple Silicon | AU, VST3 |
| Windows x86-64 | VST3 |
| Linux x86-64 | VST3 |

All three are first-class targets. There is no Standalone in the product. The P0 Standalone exists only in the preserved, approved baseline. A platform or format is called supported only after its build, tests and plug-in validation pass on that platform; one that is not qualified is announced as unsupported, never omitted silently.

## P0 (approved 2026-12-13)
The owner auditioned the AU with a guitar in Logic Pro 13 and approved it. The approved bytes are the musical regression reference ([evidence](evidence/P0-verification.md)). The original P0 brief follows, unchanged, as history.

A reproducible Apple Silicon JUCE standalone build with a plain editor and real incoming audio. VST3 and AU builds are stretch goals today, required for the macOS release. Start in digital quality at 48 kHz if needed; support 44.1/48 kHz to claim a normal DAW prototype, or explicitly document the restriction. Never call an untested mode supported. A passing DSP harness alone is not an auditionable prototype.

## Surface
Use stable parameter IDs independent of the editor. Preserve the original pot laws, especially center detents and size's delay endpoint. All controls exposed in the plain editor or disabled/labeled if not implemented yet. Freeze and Seed must be directly exercisable today.

| Control | Semantics |
|---|---|
| Density | Center: no periodic grains; left regular, right random; delay time/subdivision in delay mode |
| Time | Buffer read position; delay multiplier/slice selection in delay mode |
| Size | Grain duration, reverse/forward; maximum selects delay |
| Shape | Grain envelope / delay repeat envelope |
| Pitch | -24 to +24 semitones, original interval detents; unity center |
| Time random | Bipolar amount/distribution; center off |
| Size random | Same |
| Shape random | Same |
| Pitch random | Same, retain original pitch scaling |
| Feedback | Upstream recirculation and limiting |
| Mix | Original dry/wet blend |
| Reverb | Upstream amount |
| Freeze | Latching capture; stop writes while replay continues |
| Seed | Momentary press/release and selectable continuous/gated state; tap in delay mode |
| Quality | Digital, vintage digital, clean tape, dirty tape |
| Bypass | Clean pass-through; prototype hard bypass with safe transition, release trails only if stable |

The four random controls are not CV attenuators in this product; they use the original unpatched-CV behavior. Do not introduce a generic LFO, expression mapping or bespoke algorithm. Audio only: no CV ports, pitch-voltage external tracking, separate trigger output, automatic wavetable mode or hardware-only calibration/flash. Silence must never trigger an internal oscillator.

## Audio / UX
- Mono guitar to stereo where host permits; stereo input to stereo output; stereo-to-mono downmix only when explicitly supported and verified.
- **AUTO GAIN** (revised 2026-12-13): the original Beads hardware automatic gain control, ported faithfully (gain range, detection, time constants and position in the signal path), as an automatable on/off parameter. It is **off by default**, which keeps the approved P0 behaviour. It is saved with state and presets, and switching it must not click or jump in level.
- Input conditioning: reproduce the upstream per-media input saturation and limiting stage following the original topology, independently of AUTO GAIN. Any change that materially alters the approved Digital sound needs an A/B comparison and the owner's musical approval before it ships.
- Manual input calibration (a level set-up as in earlier Shortwav Labs designs) is on the roadmap only, not in P1; it will coexist with AUTO GAIN in a defined order.
- Document input headroom and clipping behavior. Preserve each upstream mode's dry-path coloration; bypass is clean. Don't silently add a second mix.
- Default guitar preset audible, moderate feedback, sensible mix, randomization off or modest, continuous grains; avoid the density center dead spot.
- Parameters automatable, state versioned, restore parameter values and safe runtime defaults. Captured buffer is ephemeral for P0; explain this departure from hardware. Freeze on an empty buffer after restore must not trap the user in silence.
- No visual fidelity to the Eurorack panel; original Shortwav Labs enclosure, later. Plain native JUCE editor is intentional for this phase.

## Christmas target
All four quality modes, all controls including delay/tap and AUTO GAIN; macOS AU/VST3, Windows VST3 and Linux VST3, each only once qualified (otherwise the release names the platforms it reduced). Free and open source: AGPL-3.0-only is the recommended outbound licence, pending the owner's explicit confirmation ([licensing](LICENSING.md)). Original pedal UI, 6–10 useful presets (ten approved 2026-12-13, [PRESETS.md](PRESETS.md)), documentation, reproducible source build, attribution, release artifacts and known limitations. MIDI mapping/trails optional only if core passes. No hardware port, custom preset platform, CV, or extra algorithm.
