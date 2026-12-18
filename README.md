# FRACTURE

An open-source, guitar-oriented granular texture pedal by Shortwav Labs, based on Émilie Gillet's openly released Beads DSP (MIT). Original pedal presentation and JUCE host integration; no Eurorack CV connections.

**Version 1.0.0, in release preparation (2026-12-18): no published release yet.** The owner auditioned each stage with a guitar in Logic Pro (AU): the DSP, AUTO GAIN, the four quality modes and the ten factory presets, the editor showing the pedal as a real-time 3D model, and its production UX. CI builds and tests macOS (Apple Silicon), Linux and Windows (x86-64) with the production editor; the 3D editor has been played in a DAW on macOS only ([release](docs/RELEASE.md)). FRACTURE is free software under AGPL-3.0-only (see below).

| Platform | Formats |
|---|---|
| macOS, Apple Silicon | AU, VST3 |
| Windows x86-64 | VST3 |
| Linux x86-64 | VST3 |

There is no standalone application.

## Build

Get JUCE first (the upstream DSP is vendored):

```bash
git submodule update --init --depth 1 third_party/JUCE
```

The editor page is built with Node.js and npm (Node 24 in CI; CMake runs `npm ci` in `web/` with the pinned lockfile). A build shows the production editor, the pedal as a real-time 3D model, from the four files in [`assets/pedal`](assets/pedal/README.md), which CMake checks against their pinned SHA-256s. `-DFRACTURE_FLAT_EDITOR=ON` builds a flat editor without the 3D pedal (a diagnostic and recovery fallback); `-DFRACTURE_WEB_EDITOR=OFF` builds the plain native editor (no Node.js needed). Nothing else is downloaded or needed: no private repository, account or key.

### macOS (Apple Silicon)

Requires the Xcode command-line tools, CMake 3.22 or later and Node.js with npm.

```bash
cmake -S . -B build
cmake --build build -j 8
(cd build && ctest --output-on-failure)
```

Outputs in `build/Fracture_artefacts/Release/`:

- `AU/FRACTURE.component`: copy to `~/Library/Audio/Plug-Ins/Components/`
- `VST3/FRACTURE.vst3`: copy to `~/Library/Audio/Plug-Ins/VST3/`

The builds are ad-hoc signed for local use only. They are not notarized. macOS 11 or later.

### Linux (x86-64)

Tested on Ubuntu 22.04 (glibc 2.35) with GCC 11. Packages:

```bash
sudo apt-get install cmake ninja-build g++ pkg-config libasound2-dev libfreetype-dev libfontconfig1-dev libx11-dev libxcomposite-dev libxcursor-dev libxext-dev libxinerama-dev libxrandr-dev libxrender-dev libxi-dev libwebkit2gtk-4.1-dev nodejs npm
```

(WebKitGTK 4.1 is for the editor; the plug-in loads it at run time and works without it. Use a current Node.js if your distribution's is old.)

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

The plug-in tests open an editor, so a headless machine needs a display (`xvfb-run -a ctest …`). Copy `build/Fracture_artefacts/Release/VST3/FRACTURE.vst3` to `~/.vst3/`.

### Windows (x86-64)

Tested in CI with Visual Studio 18 (MSVC 19.52, C++ desktop workload) and its CMake, from a Git Bash prompt, with Node.js. The editor needs the WebView2 SDK (NuGet package `Microsoft.Web.WebView2` 1.0.3485.44; `nuget install Microsoft.Web.WebView2 -Version 1.0.3485.44 -OutputDirectory <dir>`, then `-DJUCE_WEBVIEW2_PACKAGE_LOCATION=<dir>`). MSVC cannot build the unmodified upstream sources the tests use as their oracle, so `engine_tests` needs oracle renders made on Linux or macOS (`build/beads_oracle <dir>` there; CI copies Linux's). Without them it fails on the missing renders.

```bash
cmake -S . -B build -DFRACTURE_FOREIGN_ORACLE=<dir with the oracle renders> -DJUCE_WEBVIEW2_PACKAGE_LOCATION=<dir>
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Copy `build/Fracture_artefacts/Release/VST3/FRACTURE.vst3` to `C:\Program Files\Common Files\VST3\` (needs administrator rights). The binaries are not signed. The editor uses the Microsoft Edge WebView2 Runtime, part of Windows 11 and present on most Windows 10 machines.

## Play it (in a DAW)

1. Install the AU or VST3 as above and rescan plug-ins in your host.
2. Put FRACTURE on a mono or stereo audio track with your guitar input, and turn on input monitoring.
3. Start from the defaults: Digital quality, Density 90 %, Mix 60 %, Time 20 %. Time sets how far back in the recording the grains read: about 1.7 s at the default, so the texture trails your playing. Turn Time down for a tighter texture, up for longer echoes. The buffer starts empty, so after launch or a quality change the first wet sound takes that long to appear. Raise Mix for more texture. FREEZE holds a texture. SEED / TAP plays gated grains; hold it for 4 s to return to continuous.

## The pedal's 3D artwork

The runtime files are in [`assets/pedal`](assets/pedal/README.md). Their editable source, a self-contained Blender file, is attached to each GitHub release as a source archive (too large for the repository); [docs/ASSET-SOURCE.md](docs/ASSET-SOURCE.md) says how to get it, what it contains and how `tools/glb` regenerates the runtime files from it.

## Start here

- [PRD](docs/PRD.md): scope and controls.
- [Factory presets](docs/PRESETS.md) and [DSP behaviour](docs/DSP-BEHAVIOR.md): the approved bank, and what is established about the engine.
- Verification: [P0](docs/evidence/P0-verification.md), [P1](docs/evidence/P1-verification.md), [Freeze investigation](docs/evidence/P1-freeze-investigation.md).
- [RFC 0001](docs/RFC-0001-DSP-INTEGRATION.md): DSP port, source audit, host architecture.
- [Roadmap](docs/ROADMAP.md): status, owner acceptance and the release milestones.
- [Releasing](docs/RELEASE.md): packages, signing, the release workflow, production assets and the verification matrix.
- [Licensing and provenance](docs/LICENSING.md): FRACTURE's licence, upstream attribution, corresponding source.
- [Pedal artwork source](docs/ASSET-SOURCE.md): the Blender source and how the runtime files are made from it.
- [Branding](BRANDING.md): the Shortwav Labs name and symbol, reserved separately from the software licence.
- [Upstream modifications](docs/UPSTREAM-MODIFICATIONS.md) and [third-party notices](THIRD_PARTY_NOTICES.md).
- [Agent entry point](AGENTS.md): the workflow and constraints for coding agents working on this repository.

## Project direction

AU and VST3 on macOS (Apple Silicon), VST3 on Windows and Linux (x86-64); stereo textures from guitar or other audio sources. Twelve physical-style knobs, Freeze, Seed/Tap, quality, AUTO GAIN, bypass and ten factory presets. The production editor is a WebView showing the Blender-modelled pedal lit in real time (three.js), with input calibration, an input meter, output trim, user presets and camera views. The flat editor and the plain native JUCE editor remain diagnostic paths.

The upstream project is [pichenettes/eurorack](https://github.com/pichenettes/eurorack/tree/master/beads). FRACTURE is an independent adaptation and is not affiliated with or endorsed by the original manufacturer.

FRACTURE is free and open source: AGPL-3.0-only for its code and pedal artwork ([LICENSE](LICENSE), [licensing](docs/LICENSING.md)), with no activation, licence key, account, DRM or feature restriction. The upstream components keep their MIT and other notices, and FRACTURE's patches to the upstream MIT files are MIT too ([third-party notices](THIRD_PARTY_NOTICES.md)); the Shortwav Labs name and symbol are reserved separately ([branding](BRANDING.md)).
