# P3 verification report (candidate 0.4.0-p3)

What was verified for the P3 production editor, on what, and by which kind of check. Design and decisions are in
[P3-INTEGRATION.md](P3-INTEGRATION.md); asset provenance in [P3-ASSETS.md](P3-ASSETS.md); what only the owner can
judge in [P3-AUDITION-CHECKLIST.md](P3-AUDITION-CHECKLIST.md).

**Status: prepared for the owner's acceptance gate.** Nothing installed, merged or published.

## Levels of verification

Every result below names its level. They are not interchangeable.

| Level | What runs | What it can show | What it cannot |
|---|---|---|---|
| **Engineering editor** | the native JUCE editor (`FractureEditor`), kept for diagnostics (`FRACTURE_NATIVE_EDITOR=1`, or no WebView backend) | the processor's parameters, presets and state work without the web page | anything about the production editor |
| **Test harness** | the processor and the web editor in test executables: `fracture_plugin_tests` (headless, all platforms) and `fracture_editor_harness` (real windows and real WKWebViews, macOS) | the bridge, state, presets, page start, real-time safety, rendering, memory, teardown, under scripted conditions | a host's threading, its windows, its automation and its preset menus |
| **Production editor** | the plug-in bundle as built (AU, VST3) loaded by a validator (pluginval, auval), which opens its editor | the shipped binary loads, passes the format's checks, opens and closes its editor | how it looks and handles; a DAW's behaviour |
| **Real DAW** | the candidate in Logic Pro | everything a user meets | **not done: the owner's audition** |

## Candidate

PENDING: commit, build command, AU and VST3 tree digests, asset manifest digest (`ops/releases/0.4.0-p3/manifest.json`).

## Results

PENDING

## Limitations and what still needs the owner

PENDING
