# FRACTURE — delivery plan
December 13–24, 2026 (Chicago local time); dates are goals, not guarantees.

## Status (2026-12-18): P4 approved; P5, release engineering, at the owner's review

The owner auditioned candidate **0.5.0-p4** in Logic Pro and approved it on 2026-12-17: "I have auditioned and
approved FRACTURE 0.5.0 in Logic Pro." ([P4-AUDITION-CHECKLIST.md](P4-AUDITION-CHECKLIST.md), Outcome). P4 is
consolidated in `main` through PR [#8](https://github.com/shortwavlabs/fracture/pull/8); the candidate was not rebuilt
for it, and its archived bytes (AU tree `59e1ffd1…`, VST3 tree `14b8a411…`) stay the rollback reference
([approval record](../ops/releases/0.5.0-p4/APPROVAL.md)). The branding wording is final ([BRANDING.md](../BRANDING.md));
no software licence was adopted.

| Milestone | State |
|---|---|
| P0 to P4 | Approved by the owner after auditions in Logic Pro (AU, macOS arm64) |
| **P5, release engineering** | **In progress** ([RELEASE.md](RELEASE.md)): version 1.0.0 and AGPL-3.0-only decided (2026-12-17); the release workflow, the unsigned packaging rehearsal in CI and the release gates are in place; the pedal asset is in the repository and CI tests the production editor on all three platforms; the pedal's editable source is prepared as a release archive; three of five licensing questions settled, the bake script awaiting the owner's confirmation of rights, the WebView2 question open for Windows (2026-12-18). No candidate yet: it waits for the signing set-up, the platform decision and Windows and Linux host checks, and stops before publication |
| P6, product launch | Not started |
| P7, postmortem and standardization | Not started |

## Status (2026-12-16): P4 candidate 0.5.0-p4 installed for the owner's audition (approved 2026-12-17)

Candidate **0.5.0-p4** ([manifest](../ops/releases/0.5.0-p4/manifest.json), draft PR
[#8](https://github.com/shortwavlabs/fracture/pull/8)) is the P4 production editor UX: the header (calibration, input
meter with OVER, output trim), the preset footer, tooltips, the Shortwav Labs symbol, four camera views and free
rotation, with no frames drawn while idle. The editor changes only: no file under `src/` differs from 0.4.2-p3-glb.
On the owner's approval it was **installed on 2026-12-16** (the AU only, the archived bytes, tree `59e1ffd1…`;
auval passed, version 0.5.0, the 19 parameters as in 0.4.2: [auval record](evidence/auval-p4-0.5.0.txt)) for the
owner's audition in Logic Pro ([P4-AUDITION-CHECKLIST.md](P4-AUDITION-CHECKLIST.md), with the rollback to
0.4.2-p3-glb). On that date it was not yet approved for merging or release. The branding wording ([BRANDING.md](../BRANDING.md) and its
sentence in [LICENSING.md](LICENSING.md)) is accepted in principle: its draft marker is removed at the final P4
consolidation, and no software licence is changed or adopted in this milestone.

| Item | Owner audition | Automated verification |
|---|---|---|
| P4 editor UX (0.5.0-p4) | Approved, 2026-12-17 | `ctest` 5 of 5; pluginval strictness 10 on the VST3 (macOS arm64, with the private asset); the editor in a WKWebView test harness, not a DAW. auval on the installed AU. CI (run 49721586512) builds and validates the **public flat editor only** on macOS, Windows and Linux |

## Status (2026-12-15): P3 approved; P4, the production UX, is next

The production interface is a JUCE WebView editor showing the pedal as a PBR GLB lit in real time (three.js).
Candidate **0.4.2-p3-glb** ([manifest](../ops/releases/0.4.2-p3-glb/manifest.json)) was auditioned by the owner in
Logic Pro (AU, four instances) and approved on 2026-12-15: the architecture, its visual quality and its optimization
([P3-GLB-AUDITION-CHECKLIST.md](P3-GLB-AUDITION-CHECKLIST.md), Outcome). The owner's words on what is left: "it does
lack functionality, so we'll need to work on that. Also right now i can't change the view or rotate the pedal".

| Item | Owner audition | Automated verification |
|---|---|---|
| P2 design (Blender master V03 final) | Approved | [P2-DESIGN.md](P2-DESIGN.md) |
| P3 editor, real-time PBR GLB (0.4.2-p3-glb) | Approved, 2026-12-15 | `ctest` 5 of 5, auval, pluginval strictness 10 on AU and VST3 (macOS arm64, with the private asset). CI on macOS, Windows and Linux builds and validates the **public flat editor only**: the GLB renderer has not been run on Windows, Linux or Intel Macs |
| P3 editor, pre-rendered frames (0.4.0-p3) | Superseded; kept as a rollback candidate | [P3-VERIFICATION.md](P3-VERIFICATION.md) |

The pedal's asset (GLB, HDRI, light maps) was private until P5; since 2026-12-18 it is in
[`assets/pedal`](../assets/pedal/README.md), and every build shows the production editor.

**Next, P4 (production UX), a functional refinement and not a redesign:** header and footer functionality, input
calibration and output trim usability, contrast and legibility, preset management, tooltips and value feedback;
camera view selection, pedal rotation and a reset view, with the front orthographic view as the default and no
frames drawn while nothing moves. No DSP, preset or Blender change.

## Status (2026-12-13): P0, P1 and the factory presets approved

The musical reference for later development is candidate **0.3.1-presets**: source
`b95d28c`, record [ops/releases/0.3.1-presets/manifest.json](../ops/releases/0.3.1-presets/manifest.json),
installed for the owner's audition, and kept in the verified local archive
([PRESETS.md](PRESETS.md#candidate-031-presets)). The P0 bytes remain the regression
reference for the engine with AUTO GAIN off (`p0_reference`).

Owner listening and automated verification are separate columns. A test result is not
an audition, and an audition is not a measurement.

| Item | Owner audition (listening, Logic Pro, AU) | Automated verification |
|---|---|---|
| P0 DSP | Approved | [P0-verification.md](evidence/P0-verification.md): oracle equivalence, state, real-time checks |
| AUTO GAIN (P1) | Approved | [P1-verification.md](evidence/P1-verification.md), P1B |
| Quality modes: Digital, Vintage Digital, Clean Tape, Dirty Tape | All four approved | Qualified per medium and rate in [P1-verification.md](evidence/P1-verification.md) |
| Dirty Tape saturation | Approved; it must be preserved | The upstream firmware's Dirty Tape input soft clip in `gain_control.cc` (P1B), checked in [P1-verification.md](evidence/P1-verification.md) and described in [DSP-BEHAVIOR.md](DSP-BEHAVIOR.md#1-signal-path-and-media) |
| Freeze | Accepted as upstream behaviour, after the investigation | [P1-freeze-investigation.md](evidence/P1-freeze-investigation.md): consistent with upstream Beads by source reading and measurement, no integration defect. No hardware module was available to compare |
| Ten factory presets | All approved: seven after the first audition, Stutter, Shatter and Degraded Memory after their revision in 0.3.1 | [presets-r2.txt](evidence/presets-r2.txt): level, peaks, tails, idle, onset, recall |
| Default preset | Fracture (owner decision) | `plugin_tests`: a new instance is Fracture |
| Host program list | Deferred to final preset management (owner decision) | `getNumPrograms()` stays 1 |

The approvals and decisions are dated 2026-12-13. Owner decisions still open: the
outbound licence (AGPL-3.0-only proposed, [LICENSING.md](LICENSING.md)), and an
independent off-device backup (the local archive is on the same disk, a risk the owner
accepted for this milestone).

## Next milestones (recorded 2026-12-16)

Recorded on the owner's instruction; none is implemented before its own authorization. P5 was authorized and
started on 2026-12-17.

- **P5, release engineering:** cross-platform production builds in GitHub Actions; signing, notarization and
  distribution packaging; validation of the actual GLB editor on the supported platforms (CI validates only the public
  flat editor today); a software and asset licensing review; documentation and repository hygiene; a verified
  production backup.
- **P6, product launch:** FRACTURE stays free, with no activation, DRM or minimum payment, and the same functionality
  for everyone. Distribution, the product's pages, demonstrations and an announcement; final distribution and download
  verification.
- **P7, postmortem and standardization:** this project's methods made reusable (agent skills, Blender components, a
  plug-in repository template, release automation) and a technical write-up.

The runtime assets are published in `assets/pedal` (owner's decision, 2026-12-18); the Blender master is published
only as its sanitized copy, the release's source archive ([ASSET-SOURCE.md](ASSET-SOURCE.md)). The private master
and its design libraries are not published.

## Outstanding items, for later milestones

Recorded, not being worked on. Each needs its own authorization and, where noted, a
timebox.

1. Seed tap tempo: why fewer than four presses set a wrong delay. First timebox
   30 minutes ([PRESETS.md](PRESETS.md#seed-taps-outstanding-observation)).
2. Manual input calibration, as in earlier Shortwav Labs designs, coexisting with AUTO GAIN in a
   defined order ([PRD.md](PRD.md)).
3. Gain staging and bypass level consistency, including the +2.5 dB bypass step at
   Mix 0.
4. Digital clipping above 0 dBFS.
5. Dirty Tape's DC offset, investigated without losing its approved saturation.
6. The tape media's quieter Freeze level.
7. The narrow feedback step at short delays.
8. The remaining arm64 / x86-64 render differences.
9. Host preset management: the host program list and user presets.
10. The Blender/JUCE production interface: P2, P3 and its production UX, P4, done (see the status above).
11. Release packaging, signing and distribution (P5). Today's bundles carry only the
    linker's ad-hoc signature and fail `codesign --verify --strict`
    ([consolidation record](evidence/consolidation-main.md)).

The technical background for items 3–8 is in
[DSP-BEHAVIOR.md](DSP-BEHAVIOR.md#unresolved-questions-together).

## Christmas release
The plan as written on 2026-12-13; its P4 and P5 release steps are now P5 and P6 (above).

| Dates | Gate |
|---|---|
| Dec 14–16 | **Done 2026-12-13, approved.** P1: cross-platform builds and CI (macOS AU/VST3, Windows VST3, Linux VST3; no Standalone), AUTO GAIN and upstream input conditioning, all quality modes and rates 44.1–192 kHz, RT and host findings, tap/delay, full controls/state; a new macOS audition candidate; tests before UI |
| Dec 17–19 | **Next.** P2: distinct original pedal enclosure, Blender master, exported assets/GLB and JUCE integration per current skills; native editor remains a test path |
| Dec 20–21 | P3: candidate build; macOS AU/VST3, Windows VST3, Linux VST3, each only if qualified; pluginval/auval and representative host tests; owner audition. Test 44.1–192 kHz, state, automation, quality/freeze transitions, CPU, install/upgrade. |
| Dec 22–23 | P4: candidate seal, source build docs, preset bank, attribution/third-party notices, license, immutable artifact checksums, platform signing/notarization and packaging where required; final candidate review |
| Dec 24 | P5: publish approved free candidate and exact corresponding source; if gates fail, defer or explicitly reduce supported formats/platforms. |

## Release acceptance
No P0/P1 defects (crashes, silence, runaway feedback, severe clicks, broken state, data race, license/attribution blocker). No claims beyond tested versions/platforms. Test exact distributable bundles; record versions, hashes, build config, tests and human decision. Public GitHub release, website later if needed. No surprise feature additions.

## History: the P0 plan (2026-12-13, completed)

**P0 approved 2026-12-13** by the owner's guitar audition (Logic Pro 13, AU, 48 kHz / 64
samples); [evidence](evidence/P0-verification.md). The plan below is kept as written that
morning. Its Standalone was a P0 deliverable only; the product has none.

### P0 timeboxes (as planned that morning)
1. **P0A / 60–90 min — source & first render:** pin source/dependency revisions, license inventory, standalone native processor test with synthetic input, record build commands and one audible reference. If desktop portability blocks progress, isolate the smallest build issue; do not redesign DSP.
2. **P0B / 90–150 min — JUCE:** reuse known project scaffold only when licensed for publication. Build standalone macOS arm64, support mono/stereo routing; start at 48 kHz digital mode; wrap safe fixed-block rendering and get wet sound. Aim for 44.1 kHz bridge before end of day. Test clean bypass and default settings.
3. **P0C / 90–120 min — plain controls:** simple native JUCE editor; knobs, Freeze, Seed, bypass, quality UI (disable unqualified choices clearly), parameter state. No Blender, Three.js, WebView or graphical asset work. Run deterministic offline adapter test and basic RT/host smoke exercises.
4. **P0D / 60–90 min — audition and handoff:** deliver actual standalone app path/build command and ideally VST3 and AU. Owner plays guitar; verify sustain and sound; capture concise verdict, known omissions, exact commit/build ID and next steps. Target end of day, not an automatic release.

#### Minimum end-of-day gate (P0)
- [ ] Pinned upstream and stmlib source, licenses inspected; reproducible source build.
- [ ] Native oracle executable produces finite nonzero wet output; matching seeded direct adapter evidence or explicitly limited claim.
- [ ] Standalone starts, plays actual input and wet effect, bypasses safely; macOS arm64.
- [ ] Density, Time, Size, Shape, Pitch, Feedback, Mix, Reverb and four random controls respond musically; Freeze captures then resumes; Seed triggers or runs continuously.
- [ ] 48 kHz digital confirmed; 44.1 kHz either passing or prominently documented as unsupported. Other unqualified qualities and delay behavior marked pending, not represented as done.
- [ ] Parameter state roundtrip verified; no audio thread allocation/locking introduced; basic finite-output, variable blocks, feedback and multi-instance checks. Note exactly what was measured.
- [ ] Owner guitar audition (separate from automated tests); outstanding defects enumerated.
If blocked: preserve the smallest working result and report which gate failed. No dummy audio, hidden bypass, fabricated validation, or pressure to release.

