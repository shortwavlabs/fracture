# Releasing FRACTURE (P5)

How a FRACTURE release is built, signed, packaged, qualified and published, and where it stands. Release
engineering only: no DSP, preset or editor change. Owner listening, automated checks and DAW results are kept apart;
a check is reported only for the bytes it ran on.

**Status (2026-12-17): no release candidate exists yet.** The workflows below are written and linted; `ci.yml`
rehearses the packaging and installation unsigned on every pull request. `release.yml` has never run: it needs the
owner's decisions and credentials first ([Before the first run](#before-the-first-run)).

## Targets and packages

| Platform | Formats | Package | Signing |
|---|---|---|---|
| macOS 11 or later, Apple Silicon (arm64) | AU, VST3 | `FRACTURE-<version>-macOS-arm64.pkg`: installer with both formats selected (Customize to leave one out), into `/Library/Audio/Plug-Ins`; the Shortwav Labs symbol bottom left, in Light and Dark Mode | Developer ID (hardened runtime, timestamp), notarized, ticket stapled |
| Windows 10/11 x86-64 | VST3 | `FRACTURE-<version>-Windows-x64.zip`: the bundle, README, licence, notices | Authenticode on the plug-in DLL (Azure Artifact Signing, RFC 3161 timestamp) |
| Linux x86-64, glibc 2.35 or later | VST3 | `FRACTURE-<version>-Linux-x86_64.tar.gz`: the bundle, `install.sh` (`~/.vst3`, or `--system`), README, licence, notices | none (checksums) |

Plus `SHA256SUMS.txt` and one `provenance-<platform>.json` per package (source commit, run, runner, toolchain, pinned
inputs, the checks run: a record of what the job reported, not a signed attestation). No Standalone, no Intel Mac,
no other architecture without the owner's approval. Every package carries `LICENSE` and `THIRD-PARTY-NOTICES.txt`
(assembled from the pinned sources by `packaging/assemble-notices.py`), also inside each bundle's
`Contents/Resources`.

**Version and tag (proposed, owner to confirm):** the first public release is **1.0.0**, tag `v1.0.0`. The version
lives in `CMakeLists.txt` alone; the release workflow refuses an input that differs. There is no house tagging
convention yet; `vX.Y.Z` is GitHub's common form. Audition
candidates keep their labels (`0.5.0-p4`) and are never published.

## Two workflows, kept apart

| | `ci.yml` | `release.yml` |
|---|---|---|
| Runs on | pushes to main and release branches, every pull request | `workflow_dispatch` from `main` only |
| Editor | the public flat editor (no private asset) | the production editor: the pinned pedal asset |
| Secrets | none | only in the protected `release` environment (required reviewer: the owner; deployments from `main` only) |
| Tests | build, ctest (engine against the upstream oracle, P0 reference, state, allocations, the page in the platform's real WebView: flat), auval, pluginval 10, unsigned packaging and installation rehearsal | ctest on the production build (the page must reveal the 3D pedal), signing, notarization, install twice, auval, pluginval 10 on the installed copies, embedded-asset checks |
| Output | logs and test renders only | packages, checksums, provenance in a **draft** GitHub release; logs |

Nothing either workflow builds is ever an Actions artifact: artifacts and logs of a public repository are readable
by anyone, and a production binary carries the pedal asset. The draft release is visible only to people with write
access and creates no tag; **publishing it is a separate, explicit owner decision** (release-governance:
`release.py check`, `decide`, `review`, `authorize`). Every action in `release.yml` is pinned to a commit SHA;
`.github/dependabot.yml` proposes updates. A run that fails leaves an incomplete draft: delete it and run again (a
rebuild is a new candidate with new digests).

The release jobs fail closed: not on `main`; version not `X.Y.Z` or not `CMakeLists.txt`'s; no `LICENSE`; `ci.yml`
not passed on the commit; a release or tag for the version already present; a credential, variable or the asset
source missing; an asset file whose SHA-256 differs from `packaging/production-assets.sha256` (CMake refuses it); the
page falling back to the flat editor; any signature, notarization, installation or validation check.

## Production assets

The approved editor shows the pedal as a real-time PBR model: four files embedded in the plug-in binary (JUCE binary
data, byte for byte): `fracture_pbr_opt.glb` (38,253,112 bytes), `studio_small_09_2k.hdr`, `plate_light.png`,
`ground_ao.png`, pinned by SHA-256 in [packaging/production-assets.sha256](../packaging/production-assets.sha256)
(the bytes of 0.4.2-p3-glb and 0.5.0-p4). They are not in this repository.

| File | Origin | Redistribution |
|---|---|---|
| `fracture_pbr_opt.glb` | Shortwav Labs' own Blender master (V03), exported and optimized by `tools/glb` | the owner's decision (below) |
| `plate_light.png`, `ground_ao.png` | baked from the same master by `tools/glb` | the owner's decision |
| `studio_small_09_2k.hdr` | Poly Haven, *Studio Small 09* by Sergej Majboroda; byte-identical to Poly Haven's published 2k file (size and MD5 checked against its API, 2026-12-17) | CC0: free to redistribute |

How a release build obtains them: `release.yml` checks out a pinned commit of an asset source named in the `release`
environment, and CMake verifies every hash before the build; nothing else is accepted. **Which source, and whether
the GLB and its maps are published, is the owner's decision**, because every distributed production binary contains
them in extractable form, and under JUCE's AGPLv3 the files compiled into the binary plausibly belong to the
corresponding source its recipients must be able to obtain ([LICENSING.md](LICENSING.md), P5 review). The release
workflow is ready for either answer; it has no source configured until then. The public build and `ci.yml` never
see the asset; the flat editor remains the public, diagnostic and recovery path.

## Verification matrix

Kinds of evidence, never merged: **harness** (the real processor and editor in a test app, macOS WKWebView, not a
DAW); **CI page test** (the editor page in the platform's WebView inside `plugin_tests`, no host); **plug-in
validation** (pluginval, auval); **install** (a package on a runner); **DAW** (a person in a real host, on the
candidate's own bytes). **release.yml has not run yet: every check it would make is "not yet run".** NOT CHECKED means
no evidence at all (guitar-gear-qa's host and backend gate: each OS and backend recorded separately). CI results below are run 50161298640 (PR #9, `e30a90c`, the public flat build).

| Check | macOS WKWebView | Windows WebView2 | Linux WebKitGTK |
|---|---|---|---|
| Plug-in discovery and loading | DAW: Logic, 0.5.0-p4 AU (approved); CI: auval, pluginval 10 (flat) | CI: pluginval 10 (flat) | CI: pluginval 10 (flat) |
| Native WebView backend available, WebGL2 | CI page test: page started in 1.1 s, WebGL2 yes | CI page test: started in 8.8 s, WebGL2 yes | CI page test (Ubuntu 22.04, Xvfb): started in 0.25 s, WebGL2 yes |
| Production GLB rendering | harness and DAW (0.5.0-p4); local page test with the asset (0.5.0-p4 page): 3D pedal revealed | release page test: not yet run; **DAW: —** | release page test: not yet run; **DAW: —** |
| Camera views, rotation, reset | harness; DAW (0.5.0-p4) | **NOT CHECKED** | **NOT CHECKED** |
| Controls, hit testing, automation gestures | harness (198/200, 2 correctly occluded); DAW (0.5.0-p4) | **NOT CHECKED** | **NOT CHECKED** |
| Metering, input calibration, output trim | harness; DAW (0.5.0-p4) | **NOT CHECKED** | **NOT CHECKED** |
| Factory and user presets | harness; `plugin_tests`; DAW (0.5.0-p4) | `plugin_tests` (CI) | `plugin_tests` (CI) |
| State restoration | `plugin_tests`; DAW (0.5.0-p4) | `plugin_tests` (CI) | `plugin_tests` (CI) |
| Window sizes and display scaling | harness (four sizes; Retina) | **NOT CHECKED** | **NOT CHECKED** |
| Editor open and close | harness (10 cycles); pluginval (CI) | pluginval (CI) | pluginval (CI) |
| Idle rendering (no frames when idle) | harness | **NOT CHECKED** | **NOT CHECKED** |
| Memory and lifecycle | harness (1/2/4 editors: 1.29/2.46/4.83 GB) | **NOT CHECKED** | **NOT CHECKED** |
| Context-loss recovery | harness | **NOT CHECKED** | **NOT CHECKED** |
| Keyboard focus and assistive access | harness (focus ring in projected views) | **NOT CHECKED** | **NOT CHECKED** |
| Instance ladder (1, 2, 4 editors), instance isolation | harness (memory 1/2/4); DAW: four instances (0.4.2), 0.5.0-p4 checklist 6.1 | **NOT CHECKED** | **NOT CHECKED** |
| Embedded build with networking off (no dev server) | DAW and harness use the embedded page only (nothing is fetched) | **NOT CHECKED** | **NOT CHECKED** |
| Audio correctness and regression | CI: oracle, P0 reference; DAW (0.5.0-p4) | CI: against Linux's oracle renders | CI: oracle, P0 reference |
| Installation, upgrade, removal | CI rehearsal: unsigned `.pkg` installed twice, auval on the installed AU; release: not yet run | CI rehearsal: `.zip` into the per-user folder twice; release: not yet run | CI rehearsal: `install.sh` twice, `--system`, bad option refused; release: not yet run |
| Signature validity | release (codesign, notarization, stapler, spctl): not yet run | release (Authenticode on the installed DLL): not yet run | n/a (checksums) |

The 0.5.0-p4 results are for those audition bytes; a release candidate is new bytes (new version, Developer ID
signatures, packaging), so its gates run again on it, the owner's DAW check included (`ops/gates.json`). **The 3D
editor has never been seen in a host on Windows or Linux:** the release page test proves the page starts and reveals
the pedal in the platform's WebView on a CI runner, not that it renders correctly or performs in a DAW. Those rows
need a person on each platform (or the owner's decision to waive or drop a platform).

## Before the first run

Owner decisions and actions, in order (details for the credentials are in the owner's private checklist):

1. **Licence:** adopt FRACTURE's outbound licence (`LICENSE`), and decide the pedal asset's licence and publication
   ([LICENSING.md](LICENSING.md)).
2. **Asset source:** where the release workflow fetches the four pinned files.
3. **GitHub:** create the `release` environment (required reviewer, `main` only) with the Apple and Azure secrets and
   the variables the workflow names; add the Azure federated credential for this repository's `release` environment.
4. **Version:** set it in `CMakeLists.txt` (proposed 1.0.0), merge to `main`, let `ci.yml` pass.
5. **Run** `release` from `main`, approve the deployment, then qualify the draft's packages on each platform against
   `ops/gates.json`, record the results and decide; publication is a further explicit confirmation.

## Rollback

Until a release is published there is nothing to roll back publicly. Locally, the approved 0.5.0-p4 bytes and their
install and rollback steps stay in [P4-AUDITION-CHECKLIST.md](P4-AUDITION-CHECKLIST.md). After publication, a faulty
release is withdrawn or superseded only on the owner's confirmation (release-governance); users roll back by
reinstalling an earlier package from the releases page (macOS: remove `/Library/Audio/Plug-Ins/{Components,VST3}/FRACTURE.*`
and `sudo pkgutil --forget com.shortwavlabs.fracture.au.pkg` / `.vst3.pkg` first).
