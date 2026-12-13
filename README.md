# FRACTURE

An open-source, guitar-oriented granular texture pedal by Shortwav Labs, based on Émilie Gillet's openly released Beads DSP. Original pedal presentation and JUCE host integration; no Eurorack CV connections.

**Status (2026-12-13): P0 approved; P1 candidate 0.2.0-p1 awaiting audition.** The owner auditioned the P0 AU with a guitar in Logic Pro 13 and approved it ([evidence](docs/evidence/P0-verification.md)). P1 ([plan](docs/P1-PLAN.md), [verification](docs/evidence/P1-verification.md), [audition checklist](docs/P1-AUDITION-CHECKLIST.md)) targets macOS AU and VST3, Windows VST3 and Linux VST3, with no Standalone. The macOS (Apple Silicon), Linux and Windows (x86-64) builds pass their tests and pluginval in CI; only the macOS AU has been played in a DAW. Not a release.

## Build

Get JUCE first (the upstream DSP is vendored):

```bash
git submodule update --init --depth 1 third_party/JUCE
```

### macOS (Apple Silicon)

Requires the Xcode command-line tools and CMake 3.22 or later.

```bash
cmake -S . -B build
cmake --build build -j 8
(cd build && ctest --output-on-failure)
```

Outputs in `build/Fracture_artefacts/Release/`:

- `AU/FRACTURE.component`: copy to `~/Library/Audio/Plug-Ins/Components/`
- `VST3/FRACTURE.vst3`: copy to `~/Library/Audio/Plug-Ins/VST3/`

The builds are ad-hoc signed for local use only. They are not notarized.

### Linux (x86-64)

Tested on Ubuntu 22.04 (glibc 2.35) with GCC 11. Packages:

```bash
sudo apt-get install cmake ninja-build g++ pkg-config libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libxi-dev
```

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The plug-in tests open an editor, so a headless machine needs a display (`xvfb-run -a ctest …`). Copy `build/Fracture_artefacts/Release/VST3/FRACTURE.vst3` to `~/.vst3/`.

### Windows (x86-64)

Tested in CI with Visual Studio 18 (MSVC 19.52, C++ desktop workload) and its CMake, from a Git Bash prompt. MSVC cannot build the unmodified upstream sources the tests use as their oracle, so `engine_tests` needs oracle renders made on Linux or macOS (`build/beads_oracle <dir>` there; CI copies Linux's). Without them it fails on the missing renders.

```bash
cmake -S . -B build -DFRACTURE_FOREIGN_ORACLE=<dir with the oracle renders>
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Copy `build/Fracture_artefacts/Release/VST3/FRACTURE.vst3` to `C:\Program Files\Common Files\VST3\` (needs administrator rights). The binaries are not signed.

## Play it (in a DAW)

1. Install the AU or VST3 as above and rescan plug-ins in your host.
2. Put FRACTURE on a mono or stereo audio track with your guitar input, and turn on input monitoring.
3. Start from the defaults: Digital quality, Density 90 %, Mix 60 %, Time 20 %. Time sets how far back in the recording the grains read: about 1.7 s at the default, so the texture trails your playing. Turn Time down for a tighter texture, up for longer echoes. The buffer starts empty, so after launch or a quality change the first wet sound takes that long to appear. Raise Mix for more texture. FREEZE holds a texture. SEED / TAP plays gated grains; hold it for 4 s to return to continuous.

## Start here

- [PRD](docs/PRD.md) — scope and controls.
- [RFC 0001](docs/RFC-0001-DSP-INTEGRATION.md) — DSP port, source audit, host architecture.
- [Prototype & release plan](docs/ROADMAP.md) — today's timeboxes, acceptance and Christmas release gates.
- [Licensing & provenance](docs/LICENSING.md) — upstream attribution and proposed outbound license.
- [Upstream modifications](docs/UPSTREAM-MODIFICATIONS.md) and [third-party notices](THIRD_PARTY_NOTICES.md).
- [Agent entry point](AGENTS.md) — Shortwav Labs workflow and constraints.

## Project direction

AU and VST3 on macOS (Apple Silicon), VST3 on Windows and Linux (x86-64); stereo textures from guitar or other audio sources. Twelve physical-style knobs, Freeze, Seed/Tap, quality and bypass. A basic native JUCE editor is sufficient for the prototype. Blender assets and polished editor follow only once DSP works.

The upstream project is [pichenettes/eurorack](https://github.com/pichenettes/eurorack/tree/master/beads). FRACTURE is an independent adaptation and is not affiliated with or endorsed by the original manufacturer.

Free and open source is the release intent. See the licensing document for the proposed AGPLv3 path and required dependency/asset checks before code and binaries are distributed.
