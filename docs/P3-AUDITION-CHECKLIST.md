# P3 audition checklist (candidate 0.4.0-p3)

For the owner, with a guitar, in Logic Pro at 48 kHz with a 64-sample buffer, as for the P0, P1 and preset
auditions. This list covers what only you can decide: how the pedal looks and handles in a real host, and that the
sound is still the approved one. What was measured and tested before you, and on what, is in
[P3-VERIFICATION.md](P3-VERIFICATION.md). Write a verdict in each Result cell (accept, fix, or a note). Leave untried
items empty.

**Installed 2026-12-15, AU only** (the steps below were run and verified: tree `4228c037846b…`, auval passed at 0.4.0,
P3-VERIFICATION). Before that, the approved 0.3.1-presets AU was installed. The
candidate has the same AU identity (`aufx Frct SwLb`), so installing it replaces 0.3.1 in Logic. 0.3.1 stays
preserved in `auditions/p1-presets-r2-candidate-20261213/` and can be put back at any time (Rollback, below).

## Install (only when you decide to)

From the repository folder, with Logic closed. First check that the installed AU is 0.3.1:

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

It prints `2b7b2ae81538…` (0.3.1). Then replace it with the candidate and check the copy:

```bash
rm -rf ~/Library/Audio/Plug-Ins/Components/FRACTURE.component && ditto auditions/p3-candidate-20261214/AU/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/FRACTURE.component
```

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

```bash
auval -v aufx Frct SwLb
```

The second command must print `4228c037846b…` (the candidate's AU tree, `ops/releases/0.4.0-p3/au.tree.txt`). Run
auval until it reports version 0.4.0 (0x400): the first run after a swap can still report the previous version. Its
result is part of the evidence: this candidate's AU could not be validated before the install, since that needs the
install (P3-VERIFICATION.md, Limitations). The VST3 is optional (Logic does not use it):

```bash
ditto auditions/p3-candidate-20261214/VST3/FRACTURE.vst3 ~/Library/Audio/Plug-Ins/VST3/FRACTURE.vst3
```

## Rollback to 0.3.1-presets

With Logic closed:

```bash
rm -rf ~/Library/Audio/Plug-Ins/Components/FRACTURE.component && ditto auditions/p1-presets-r2-candidate-20261213/AU/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/FRACTURE.component
```

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

```bash
auval -v aufx Frct SwLb
```

It prints `2b7b2ae81538…`, and auval reports 0.3.1 (0x301). If you installed the VST3, remove it with
`rm -rf ~/Library/Audio/Plug-Ins/VST3/FRACTURE.vst3`. Projects saved with 0.4.0 that use OUTPUT TRIM or a non-default
calibration open in 0.3.1 without them (0.3.1 ignores both).

## 1. The approved sound (musical reference)

At the default calibration (+12 dBu) and OUT 0.0 dB, the signal path is bit-identical to 0.3.1: the P0 reference
renders and the factory preset evidence are unchanged. Confirm by ear.

| # | Check | Try | Result |
|---|---|---|---|
| 1.1 | Each factory preset sounds as approved | Step through the ten with `<` `>` and the menu; play your usual phrases | |
| 1.2 | Bypass is unchanged | Footswitch on and off while playing; no click, level matched | |
| 1.3 | An old project opens as it was | A project saved with 0.3.1: same sound, calibration +12, OUT 0.0 dB | |

## 2. Calibration and output trim

| # | Check | Try | Result |
|---|---|---|---|
| 2.1 | Calibration matches your interface | Set "0 dBFS =" to your interface's level; play with AUTO GAIN off, then on | |
| 2.2 | **Decision 1**: output normalization by 1 / g_in (implemented) or calibration on the input only | With AUTO GAIN on, set a calibration far from your interface's (e.g. −10 dBu): the output rises by up to 19 dB. Keep this behaviour, or change it? | |
| 2.3 | Input meter | Reads your playing; turns hot near full scale; keeps reading in bypass | |
| 2.4 | OUT trim: automation | Automate OUT in Logic; smooth, no zipper noise; bypass unaffected | |
| 2.5 | OUT trim: presets | A factory preset leaves OUT alone; a user preset saved with OUT −6 dB restores it | |
| 2.6 | Calibration is per session | Saved with the project; never changed by a preset | |

## 3. The pedal (production editor)

The production editor draws the V03-final pedal (3D, embedded GLB). Compare it with the V03 renders (private, in
your Blender workspace: `fracture/v03/final/renders/`, e.g. `PLUGIN_FRONT_1440.png`). Check on each display you use (Retina and, if you have one, a standard-resolution display).

| # | Check | Try | Result |
|---|---|---|---|
| 3.1 | Looks like the approved V03 pedal | 720 px; compare paisley, wear, legends, knobs, LEDs with the V03 renders | |
| 3.2 | Sizes 620, 720, 840, 980 | Footer size menu; nothing clipped or stretched; the size is kept with the project | |
| 3.3 | **Decision 2**: composition | Header and footer sit in the V03 camera's margins over the frame. Accept, or a smaller pedal with the chrome outside it? | |
| 3.4 | Legends and dashes readable | At every size, on each display | |
| 3.5 | Knobs and trims | Drag up/down; Shift for fine; double-click or Alt-click resets; arrow keys when focused; tooltip shows the value | |
| 3.6 | Toggles | AUTO GAIN, SEED CONT., FREEZE: click flips the bat and the parameter | |
| 3.7 | MODE | Press cycles the four media; LED colour and "MODE:" text follow | |
| 3.8 | SEED / TAP | Hold re-seeds (momentary); hold 4 s returns to continuous | |
| 3.9 | Bypass footswitch and LED | Press travels; LED lit while engaged | |
| 3.10 | Display | Preset name on one line, fixed size; a long user name ends in "..."; hover shows the full name | |
| 3.11 | Licence placeholder | "FREE": explains, collects nothing, gates nothing | |
| 3.12 | Rendered pedal (look only: the rendering architecture is reviewed separately, P3-RENDERING-ARCHITECTURE.md) | The pedal is Cycles renders of the master for this one view (P3-ASSETS). Compare metals, LEDs, knobs, trims and the footswitch with the V03 render. The spun inserts show their spin rings more sharply than the V03 renders do (P3-VERIFICATION): accept, or ask for them softer. Turn knobs: the pointer turns, wear and insert spin marks stay. Press MODE, BYPASS, SEED and the toggles: these states have no V03 reference image. Accept? | |
| 3.13 | LEDs | Glass lenses over a lit die: MODE (white/colour per medium) and BYPASS (red). Compare with the render | |
| 3.14 | **Decision 3**: dash outlines | The four mode-legend dashes' dark outline is 0.24 mm wide, twice the V03 master's 0.12 mm, the narrowest of the widths tried that keeps every dash at 3:1 or more at all sizes on a standard-resolution display (P3-INTEGRATION §10). On a Retina display 0.12 mm already passed. Keep 0.24 mm, or another width? | |

## 4. Host behaviour

| # | Check | Try | Result |
|---|---|---|---|
| 4.1 | Automation moves the pedal | Automate a knob, a toggle and MODE; the editor follows during playback | |
| 4.2 | Save and reopen | Project restores values, calibration, OUT, size; the editor shows them | |
| 4.3 | Logic's preset menu | The ten factory presets, in order; choosing one updates the editor | |
| 4.4 | User presets | Save, Save As, Rename, Delete (to the Trash); "(modified)" after an edit | |
| 4.5 | Two instances | Two tracks: a preset saved in one appears in the other's menu | |
| 4.6 | Editor open and close | Open and close the window repeatedly while playing; no glitch, no crash | |
| 4.7 | CPU | Logic's CPU meter with the editor closed, then open, at 48 kHz / 64 | |

## Verdict

| | Result |
|---|---|
| Accept candidate 0.4.0-p3 | |
| Decision 1 (calibration normalization) | |
| Decision 2 (composition) | |
| Decision 3 (dash outline width) | |
