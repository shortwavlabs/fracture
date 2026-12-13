# FRACTURE — product requirements
Status: accepted direction / implementation pending • 2026-12-13

## Purpose
Make a musical, immediate granular guitar effect from the public Beads engine. Keep the panel's musical vocabulary while adapting its connections and interaction to a pedal. Free source and binaries; no account, activation, telemetry or network requirement.

## P0 — today (Chicago local time)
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
- Mono guitar to stereo where host permits; stereo input to stereo output; stereo-to-mono downmix only when explicitly supported and verified. Standalone input selector must make single interface input easy to use.
- Fixed unity/nominal DAW input mapping first; no hardware AGC pumping. Document input headroom and clipping behavior. Preserve each upstream mode's dry-path coloration; bypass is clean. Don't silently add a second mix.
- Default guitar preset audible, moderate feedback, sensible mix, randomization off or modest, continuous grains; avoid the density center dead spot.
- Parameters automatable, state versioned, restore parameter values and safe runtime defaults. Captured buffer is ephemeral for P0; explain this departure from hardware. Freeze on an empty buffer after restore must not trap the user in silence.
- No visual fidelity to the Eurorack panel; original Shortwav Labs enclosure, later. Plain native JUCE editor is intentional for this phase.

## Christmas target
All four quality modes, all controls including delay/tap, macOS AU/VST3/standalone and Windows VST3/standalone if qualified (otherwise announce macOS only). Original pedal UI, 6–10 useful presets, documentation, reproducible source build, attribution, release artifacts and known limitations. MIDI mapping/trails optional only if core passes. No hardware port, custom preset platform, CV, or extra algorithm.
