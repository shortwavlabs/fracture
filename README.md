# FRACTURE

An open-source, guitar-oriented granular texture pedal by Shortwav Labs, based on Émilie Gillet's openly released Beads DSP. Original pedal presentation and JUCE host integration; no Eurorack CV connections.

**Status (2026-12-13): P0 approved, P1 in progress.** The owner auditioned the P0 AU with a guitar in Logic Pro 13 and approved it ([evidence](docs/evidence/P0-verification.md)). P1 ([plan](docs/P1-PLAN.md)) targets macOS AU and VST3, Windows VST3 and Linux VST3, with no Standalone. Only macOS (Apple Silicon) builds have been tested so far. Not a release.

## Build (macOS, Apple Silicon)

Requires the Xcode command-line tools and CMake 3.22 or later.

```bash
git submodule update --init --depth 1 third_party/JUCE
cmake -S . -B build
cmake --build build -j 8
(cd build && ctest --output-on-failure)
```

Outputs in `build/Fracture_artefacts/Release/`:

- `AU/FRACTURE.component`: copy to `~/Library/Audio/Plug-Ins/Components/`
- `VST3/FRACTURE.vst3`: copy to `~/Library/Audio/Plug-Ins/VST3/`

The builds are ad-hoc signed for local use only. They are not notarized.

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
