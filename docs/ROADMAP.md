# FRACTURE — delivery plan
December 13–24, 2026 (Chicago local time); dates are goals, not guarantees. Keep WILDBAND's workstream separate.

**P0 approved 2026-12-13** by the owner's guitar audition (Logic Pro 13, AU, 48 kHz / 64 samples); [evidence](evidence/P0-verification.md). The P0 timeboxes below are history. Current work: [P1 plan](P1-PLAN.md).

**Presets (2026-12-13).** Ten provisional presets ([PRESETS.md](PRESETS.md)). After the first audition seven are approved; Stutter, Shatter and Degraded Memory were revised in candidate 0.3.1-presets, installed for the owner's audition. Owner's decisions: no Blender development (P2) until the preset audition is complete. Seed tap tempo is a later timeboxed investigation, 30 minutes at first. The host program list waits for the final preset-management development.

## Today: four timeboxes
1. **P0A / 60–90 min — source & first render:** pin source/dependency revisions, license inventory, standalone native processor test with synthetic input, record build commands and one audible reference. If desktop portability blocks progress, isolate the smallest build issue; do not redesign DSP.
2. **P0B / 90–150 min — JUCE:** reuse known project scaffold only when licensed for publication. Build standalone macOS arm64, support mono/stereo routing; start at 48 kHz digital mode; wrap safe fixed-block rendering and get wet sound. Aim for 44.1 kHz bridge before end of day. Test clean bypass and default settings.
3. **P0C / 90–120 min — plain controls:** simple native JUCE editor; knobs, Freeze, Seed, bypass, quality UI (disable unqualified choices clearly), parameter state. No Blender, Three.js, WebView or graphical asset work. Run deterministic offline adapter test and basic RT/host smoke exercises.
4. **P0D / 60–90 min — audition and handoff:** deliver actual standalone app path/build command and ideally VST3 and AU. Owner plays guitar; verify sustain and sound; capture concise verdict, known omissions, exact commit/build ID and next steps. Target end of day, not an automatic release.

### Minimum end-of-day gate (P0)
- [ ] Pinned upstream and stmlib source, licenses inspected; reproducible source build.
- [ ] Native oracle executable produces finite nonzero wet output; matching seeded direct adapter evidence or explicitly limited claim.
- [ ] Standalone starts, plays actual input and wet effect, bypasses safely; macOS arm64.
- [ ] Density, Time, Size, Shape, Pitch, Feedback, Mix, Reverb and four random controls respond musically; Freeze captures then resumes; Seed triggers or runs continuously.
- [ ] 48 kHz digital confirmed; 44.1 kHz either passing or prominently documented as unsupported. Other unqualified qualities and delay behavior marked pending, not represented as done.
- [ ] Parameter state roundtrip verified; no audio thread allocation/locking introduced; basic finite-output, variable blocks, feedback and multi-instance checks. Note exactly what was measured.
- [ ] Owner guitar audition (separate from automated tests); outstanding defects enumerated.
If blocked: preserve the smallest working result and report which gate failed. No dummy audio, hidden bypass, fabricated validation, or pressure to release.

## Christmas release
| Dates | Gate |
|---|---|
| Dec 14–16 | P1: cross-platform builds and CI (macOS AU/VST3, Windows VST3, Linux VST3; no Standalone), AUTO GAIN and upstream input conditioning, all quality modes and rates 44.1–192 kHz, RT and host findings, tap/delay, full controls/state; a new macOS audition candidate; tests before UI |
| Dec 17–19 | P2: distinct original pedal enclosure, Blender master, exported assets/GLB and JUCE integration per current skills; native editor remains a test path |
| Dec 20–21 | P3: candidate build; macOS AU/VST3, Windows VST3, Linux VST3, each only if qualified; pluginval/auval and representative host tests; owner audition. Test 44.1–192 kHz, state, automation, quality/freeze transitions, CPU, install/upgrade. |
| Dec 22–23 | P4: candidate seal, source build docs, preset bank, attribution/third-party notices, license, immutable artifact checksums, platform signing/notarization and packaging where required; final candidate review |
| Dec 24 | P5: publish approved free candidate and exact corresponding source; if gates fail, defer or explicitly reduce supported formats/platforms. |

## Release acceptance
No P0/P1 defects (crashes, silence, runaway feedback, severe clicks, broken state, data race, license/attribution blocker). No claims beyond tested versions/platforms. Test exact distributable bundles; record versions, hashes, build config, tests and human decision. Public GitHub release, website later if needed. No surprise feature additions.
