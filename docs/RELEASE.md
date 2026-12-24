# Releasing FRACTURE (P5)

How a FRACTURE release is built, signed, packaged, qualified and published, and where it stands. Release
engineering only: no DSP, preset or editor change. Owner listening, automated checks and DAW results are kept apart;
a check is reported only for the bytes it ran on.

**Status (2026-12-23): 1.0.0 release candidates exist for all three platforms, built from `main` `d8bcad8`. The owner
decided on 2026-12-23 to release all three together. Windows and Linux are released without their host and
installer checks, which were not performed: that is an owner decision, not a test result, and the limitation is
stated in the README and the release notes. The qualification record is [`ops/releases/1.0.0/`](../ops/releases/1.0.0/)
(manifest, gate results with their labels, the open limitation). Not yet published.**

| Candidate | SHA-256 | Built by | State |
|---|---|---|---|
| `FRACTURE-1.0.0-macOS-arm64.pkg` | `5845c700aed72e6ae3f5bf9648ebae12891c3b23be1765d4f71fb39062552c91` | release run 50330924767 | Developer ID signed, notarized, stapled; installed twice, auval and pluginval 10 on the runner; installed and loaded by the owner on a second Mac. Prepared for publication, on the owner's authorization |
| `FRACTURE-1.0.0-Windows-x64.zip` | `09dace9598f5302c84740af78ded5512f2d045730f3ce8cc8d09a87bc66bd827` | release run 50338568036 | Authenticode valid and timestamped; pluginval 10 on the runner. Released by the owner's decision (2026-12-23) without the host and installer checks ([HOST-ACCEPTANCE.md](HOST-ACCEPTANCE.md): not performed); the WebView2 loader question closed by the owner's distribution decision ([LICENSING.md](LICENSING.md)) |
| `FRACTURE-1.0.0-Linux-x86_64.tar.gz` | `07dc9bf2c4da50d5e54f8dd71dbc684450dbb4218c8fd8a2e403d10e0089a5d3` | release run 50338568036 | pluginval 10 on the runner. Released by the owner's decision (2026-12-23) without the host and installer checks ([HOST-ACCEPTANCE.md](HOST-ACCEPTANCE.md): not performed) |

The Windows and Linux candidates, kept unchanged in a separate unpublished draft, join the `v1.0.0` draft as the same
bytes (digests compared), with their lines in `SHA256SUMS.txt` and in the availability table. Candidates are never rebuilt
to be published: the published bytes are the qualified ones. The pedal's source archive
(`FRACTURE-1.0.0-pedal-source.zip`, `81eaa36e…86b7`) is attached to the release from its first publication.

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

**Version and tag (the owner's decision, 2026-12-17):** the first public release is **1.0.0**, tag `v1.0.0`, created
only when the owner publishes the draft. The version lives in `CMakeLists.txt` alone (`project(FRACTURE VERSION
1.0.0)`); the release workflow refuses an input that differs. Audition candidates keep their labels (`0.5.0-p4`) and
are never published.

## Two workflows, kept apart

| | `ci.yml` | `release.yml` |
|---|---|---|
| Runs on | pushes to main and release branches, every pull request | `workflow_dispatch` from `main` only, for the platforms named in its `platforms` input |
| Editor | the production editor from `assets/pedal`, and the flat fallback's page test in a second, test-only build | the production editor from `assets/pedal` |
| Secrets | none | only in the protected `release` environment (required reviewer: the owner; deployments from `main` only) |
| Tests | build, ctest (engine against the upstream oracle, P0 reference, state, allocations, the page in the platform's real WebView with the 3D pedal revealed), the flat fallback's page test, auval, pluginval 10, embedded-asset checks, unsigned packaging and installation rehearsal | ctest on the production build (the page must reveal the 3D pedal), signing, notarization, install twice, auval, pluginval 10 on the installed copies, embedded-asset checks |
| Output | logs and test renders only | packages, checksums, provenance in a **draft** GitHub release; logs |

**Three kinds of evidence, kept apart:** *automated qualification* (`ci.yml`: every commit, unsigned, nothing kept);
*release-candidate builds* (`release.yml`: signed packages in a draft, one candidate per platform); *public release
qualification* (the gates in `ops/gates.json` on those exact packages, host checks by a person included). Each platform
is its own candidate: a run builds the platforms it is given, and a later run with `add_to_draft` adds other platforms
to the same draft, only from the same commit; a package already attached is never replaced, and `SHA256SUMS.txt` (the
index, rewritten then) lists every package the draft holds, each verified. The Windows package is not published
while the WebView2 loader question is open ([LICENSING.md](LICENSING.md)).

Nothing either workflow builds is ever an Actions artifact: artifacts and logs of a public repository are readable
by anyone, and nothing is distributed before the owner's decision. The draft release is visible only to people with write
access and creates no tag; **publishing it is a separate, explicit owner decision** (release-governance:
`release.py check`, `decide`, `review`, `authorize`). Every action in `release.yml` is pinned to a commit SHA;
`.github/dependabot.yml` proposes updates. A run that fails leaves an incomplete draft: delete it and run again (a
rebuild is a new candidate with new digests).

The release jobs fail closed: not on `main`; version not `X.Y.Z` or not `CMakeLists.txt`'s; no `LICENSE`; `ci.yml`
not passed on the commit; a credential or variable missing; an asset file missing or with a SHA-256 other than
`packaging/production-assets.sha256`'s (CMake refuses it); the page falling back to the flat editor; any signature,
notarization, installation or validation check. `scripts/release_checks.py` (self-tested in CI and in the
preflight) decides three things the earlier draft of this workflow decided loosely:

- **The tag:** `git ls-remote --exit-code` answers *exists* (0), *confirmed absent* (2, the remote answered with no
  such ref) or *unknown* (anything else: network, authentication, a wrong URL). Only *confirmed absent* lets the run
  go on; a failed query never counts as absent.
- **An existing release:** every page of the releases list is read (drafts included), not only the first 100.
- **The upload destination:** before every file, the release must exist, still be a draft, belong to this
  repository, be a FRACTURE release, and carry this run's tag and source commit; anything else refuses the upload.
  The same check runs again before `SHA256SUMS.txt` is attached. Nothing in either workflow publishes a release or
  creates a tag.

## Production assets

The approved editor shows the pedal as a real-time PBR model: four files embedded in the plug-in binary (JUCE binary
data, byte for byte): `fracture_pbr_opt.glb` (38,245,068 bytes), `studio_small_09_2k.hdr`, `plate_light.png`,
`ground_ao.png`, pinned by SHA-256 in [packaging/production-assets.sha256](../packaging/production-assets.sha256)
(the bytes of 0.5.0-p4, except the GLB's JSON part, cleaned of development metadata and a third party's mark used as
a mesh style name; its binary part is unchanged and its rendering byte-identical: [ASSET-SOURCE.md](ASSET-SOURCE.md)). By the owner's decision they are published with the source, in
[`assets/pedal`](../assets/pedal/README.md), under AGPL-3.0-only (the HDRI stays CC0): about 46 MB, under GitHub's
file limits, so plain Git rather than Git LFS (whose bandwidth quota would meter every CI checkout). Anyone can then
build the production editor with no private infrastructure, and CI tests it on every platform.

| File | Origin | Redistribution |
|---|---|---|
| `fracture_pbr_opt.glb` | Shortwav Labs' own Blender master (V03), exported and optimized by `tools/glb`; JSON part cleaned for publication | AGPL-3.0-only |
| `plate_light.png`, `ground_ao.png` | baked from the same master by `tools/glb` | AGPL-3.0-only |
| `studio_small_09_2k.hdr` | Poly Haven, *Studio Small 09* by Sergej Majboroda; byte-identical to Poly Haven's published 2k file (size and MD5 checked against its API, 2026-12-17) | CC0: free to redistribute |

Every build, `release.yml` included, takes them from the checkout; CMake verifies every hash, and
`scripts/check-release-bundle.py` checks that the built, signed and installed binaries embed them byte for byte. No
private repository, deploy key or secret is involved. The flat editor (`-DFRACTURE_FLAT_EDITOR=ON`) remains the
diagnostic and recovery fallback. The editable Blender source (a sanitized, self-contained copy of the master) is the
release's source archive `FRACTURE-<version>-pedal-source.zip`, attached to the draft before it is published; its
SHA-256 is recorded in [ASSET-SOURCE.md](ASSET-SOURCE.md) at the tagged commit (gate `editable-source`).

## Verification matrix

Kinds of evidence, never merged: **harness** (the real processor and editor in a test app, macOS WKWebView, not a
DAW); **CI page test** (the editor page in the platform's WebView inside `plugin_tests`, no host); **plug-in
validation** (pluginval, auval); **install** (a package on a runner); **DAW** (a person in a real host, on the
candidate's own bytes). **This matrix records the evidence from before release.yml ran; its "release: not yet run" cells are answered by release run 50338568036 and the owner's checks, recorded in [`ops/releases/1.0.0/`](../ops/releases/1.0.0/).** NOT CHECKED means
no evidence at all (guitar-gear-qa's host and backend gate: each OS and backend recorded separately). CI results below are run 50219919456 (PR #9, `c565555`, the production build with `assets/pedal`, and the flat fallback's page test).

| Check | macOS WKWebView | Windows WebView2 | Linux WebKitGTK |
|---|---|---|---|
| Plug-in discovery and loading | DAW: Logic, 0.5.0-p4 AU (approved); CI: auval (built and installed), pluginval 10 on AU and VST3 (production) | CI: pluginval 10 (production) | CI: pluginval 10 (production) |
| Native WebView backend available, WebGL2 | CI page test: WebGL2 yes | CI page test: WebGL2 yes | CI page test (Ubuntu 22.04, Xvfb, WebKitGTK 2.50): WebGL2 yes |
| Production GLB rendering | harness (the shipped asset: captures equal the approved asset's) and DAW (0.5.0-p4); CI page test: page started after 31 s (the pedal loaded; software rendering on a GPU-less runner), 3D pedal revealed 5.3 s later | CI page test: started after 147 s, 3D pedal revealed 3.2 s later; release page test: not yet run; **DAW: NOT CHECKED** | CI page test: started after 153 s, 3D pedal revealed 8.1 s later; release page test: not yet run; **DAW: NOT CHECKED** |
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

**Criterion change (2026-12-18), the page test's start allowance.** `plugin_tests` waited 30 s for the page to start,
a limit set while CI built the flat editor. The page signals its start only after the 3D pedal has loaded, which on
CI's hosted runners took 31 s (macOS), 147 s (Windows) and 153 s (Linux) in run 50219919456, against 2.7 s on an
Apple GPU here. Why the runners are that slow was not measured (no GPU acceleration there is the likely reason, not
established). **The 600 s are a functional-test allowance, not a start-up performance target:** what a user may be
asked to wait is judged in the host gates (`mac-host`, `win-host`, `linux-host`), against a few seconds. The production build now allows 600 s; the flat page keeps 30 s. What the test requires is unchanged: the
3D pedal revealed, never the flat fallback.

**Linux rendering risk (for `linux-host`).** JUCE's WebKitGTK backend sets WebKit's hardware-acceleration policy to
*never* (`juce_WebBrowserComponent_linux.cpp`, JUCE `be29c814`), so on Linux the 3D editor is rendered without GPU
acceleration even on a desktop with a GPU. The 153 s above are a runner's software-rendering figure; how long the
editor takes to appear, and how smoothly it moves, on a real Linux desktop is not known until `linux-host` measures
it. **Windows (for `win-host`):** the same is unknown for WebView2 on a real Windows machine; CI shows only that the
page starts, WebGL2 is available and the pedal is revealed, not interaction or frame rate.

The 0.5.0-p4 results are for those audition bytes; a release candidate is new bytes (new version, Developer ID
signatures, packaging), so its gates run again on it, the owner's DAW check included (`ops/gates.json`). **The 3D
editor has never been seen in a host on Windows or Linux:** the release page test proves the page starts and reveals
the pedal in the platform's WebView on a CI runner, not that it renders correctly or performs in a DAW. Those rows
need a person on each platform (or the owner's decision to waive or drop a platform).

## Proposed supported platforms for 1.0.0

| Platform | Formats | Proposal | Condition |
|---|---|---|---|
| macOS 11 or later, Apple Silicon | AU, VST3 | **Release** | The release gates on the signed, notarized package, including the owner's Logic check of those bytes (`mac-host`) |
| Windows 10/11 x86-64 | VST3 | **Release only if qualified** | The 3D editor seen working in a real host on Windows (`win-host`, `win-installer`), not only in CI |
| Linux x86-64, glibc 2.35+ | VST3 | **Release only if qualified** | The same in a real host on Linux (`linux-host`, `linux-installer`) |

If Windows or Linux is not qualified when macOS is, the recommendation is a **staggered release**: publish macOS
1.0.0 and list the other platforms as coming, rather than claim support that was not shown. Waiving `win-host` or
`linux-host` is the owner's explicit decision only. No standalone application, Intel Mac or other architecture.

## Before the first run

Owner decisions and actions, in order (the credential steps are in the owner's private checklist):

1. ~~Provenance review~~ and ~~editable source~~: done 2026-12-18 (assets committed; the source archive prepared,
   its hash in [ASSET-SOURCE.md](ASSET-SOURCE.md); the bake script licensed, [LICENSING.md](LICENSING.md)).
2. **Platforms for 1.0.0:** the WebView2 loader question ([LICENSING.md](LICENSING.md), open question) concerns the
   Windows binary only; decide whether Windows ships with 1.0.0 or follows (staggered release, below).
3. **GitHub:** create the `release` environment (required reviewer, `main` only) with the Apple and Azure secrets and
   the variables the workflow names; add the Azure federated credential for this repository's `release` environment.
4. **Merge** the release-engineering PR; `ci.yml` must pass on `main` with the production editor on all three
   platforms.
5. **Run** `release` from `main` with version `1.0.0`, approve the deployment, then qualify the draft's packages on
   each platform against `ops/gates.json`, record the results and decide.
6. **Attach the source archive** `FRACTURE-1.0.0-pedal-source.zip` to the draft (its SHA-256 must equal the one in
   [ASSET-SOURCE.md](ASSET-SOURCE.md) at the tagged commit) and say in the release notes where the artwork's source
   is. Publishing the draft (which creates the tag) is a further explicit confirmation, and the archive stays
   attached as long as the release's binaries are offered.

## Rollback

Until a release is published there is nothing to roll back publicly. Locally, the approved 0.5.0-p4 bytes and their
install and rollback steps stay in [P4-AUDITION-CHECKLIST.md](P4-AUDITION-CHECKLIST.md). After publication, a faulty
release is withdrawn or superseded only on the owner's confirmation (release-governance); users roll back by
reinstalling an earlier package from the releases page (macOS: remove `/Library/Audio/Plug-Ins/{Components,VST3}/FRACTURE.*`
and `sudo pkgutil --forget com.shortwavlabs.fracture.au.pkg` / `.vst3.pkg` first).
