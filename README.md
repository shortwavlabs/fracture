# FRACTURE

An open-source, guitar-oriented granular texture pedal by Shortwav Labs, based on Émilie Gillet's openly released Beads DSP. Original pedal presentation and JUCE host integration; no Eurorack CV connections.

**Status (2026-12-13):** project initialization; no validated plugin build yet. Target: an audible, plain-JUCE prototype on macOS by the end of December 13 (Chicago time), then a free Christmas release, subject to qualification. This is an integration sprint, not a DSP invention project.

## Start here

- [PRD](docs/PRD.md) — scope and controls.
- [RFC 0001](docs/RFC-0001-DSP-INTEGRATION.md) — DSP port, source audit, host architecture.
- [Prototype & release plan](docs/ROADMAP.md) — today's timeboxes, acceptance and Christmas release gates.
- [Licensing & provenance](docs/LICENSING.md) — upstream attribution and proposed outbound license.
- [Agent entry point](AGENTS.md) — Shortwav Labs workflow and constraints.

## Project direction

AU/VST3/standalone, first on Apple Silicon; stereo textures from guitar or other audio sources. Twelve physical-style knobs, Freeze, Seed/Tap, quality and bypass. A basic native JUCE editor is sufficient for the prototype. Blender assets and polished editor follow only once DSP works.

The upstream project is [pichenettes/eurorack](https://github.com/pichenettes/eurorack/tree/master/beads). FRACTURE is an independent adaptation and is not affiliated with or endorsed by the original manufacturer.

Free and open source is the release intent. See the licensing document for the proposed AGPLv3 path and required dependency/asset checks before code and binaries are distributed.
