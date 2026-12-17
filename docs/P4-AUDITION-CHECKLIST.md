# P4 audition checklist (candidate 0.5.0-p4)

For the owner, with a guitar, in Logic Pro at 48 kHz with a 64-sample buffer, as for the earlier auditions. This
candidate changes the editor only: no file under `src/` differs from the approved 0.4.2-p3-glb, so the sound, the
parameters, the factory presets and the saved state are those of 0.4.2 (only the version number in the build changes).
The pedal is the approved V4 GLB, unchanged. Write a verdict in each Result cell; leave untried items empty.

What was measured before you, and on what, is summarised at the end ([Measured before the audition](#measured-before-the-audition)).
None of it was run in Logic or any other host: the audition is the first time the editor runs in a DAW.

## Outcome: approved by the owner, 2026-12-17

The owner auditioned the installed 0.5.0-p4 AU (tree `59e1ffd1…`) in Logic Pro and approved it. Verbatim:

> I have auditioned and approved FRACTURE 0.5.0 in Logic Pro.

Approved: the P4 production editor UX as built from `6a263b4`. The owner gave one verdict for the candidate; the
Result cells below were not filled one by one. The archived bytes are unchanged (AU tree `59e1ffd1…`, VST3 tree
`14b8a411…`, checked again on 2026-12-17) and stay the rollback reference; the AU is still installed. Proper signing
and notarization, packaging, and the production editor on Windows and Linux are P5, release engineering
([roadmap](ROADMAP.md)). The sections below are kept as written for the audition.

**What is new since 0.4.2:**

- **Header:** the Shortwav Labs symbol; the input calibration ("0 dBFS =") with a reset; an input meter in dBu with
  OVER; the camera's view menu and a reset button; OUT, the output trim (drag, keys, double-click to 0 dB).
- **Footer:** the preset menu (factory and user groups) with Save, Save As, Rename and Delete; the window size menu
  named Small, Medium (default), Large and X-Large.
- **Tooltips** on every control and header and footer item (hover, or keyboard focus).
- **Camera:** four views (Front, the default and the approved orthographic view; Right ¾, Left ¾ and Rear ¾), free
  rotation by dragging the background (at most 60° from vertical), double-click on the background or ↺ for Front.
  Choosing a view while a knob, OUT or a rotation is held ends that gesture first.
- No frames are drawn while nothing moves, in any view.

## Install

**Installed on 2026-12-16 at 13:47 UTC on the owner's approval** (the AU only; Logic was closed). The installed tree
printed `59e1ffd1…`; auval passed at its first run and reported 0.5.0 (0x500), its output identical to 0.4.2's
record apart from timings and the editor's generated view class name, so the 19 parameters are unchanged
([auval record](evidence/auval-p4-0.5.0.txt)). The replaced 0.4.2 bundle was moved to the Trash
(`FRACTURE-0.4.2-p3-glb-replaced-20261216.component`, tree `268f00a3…`) rather than deleted with the `rm -rf` below;
the rollback uses the copy preserved in `auditions/`. No user preset existed to preserve: the plug-in's preset folder
had not been created and Logic's FRACTURE preset folder was empty, before and after. The commands:

From the checkout holding `auditions/`, with Logic closed. First check that the installed AU is 0.4.2-p3-glb; it prints
`268f00a34bd2…`:

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

Replace it with the candidate:

```bash
rm -rf ~/Library/Audio/Plug-Ins/Components/FRACTURE.component && ditto auditions/p4-candidate-0.5.0/AU/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/FRACTURE.component
```

Check the copy; it must print `59e1ffd1e40217541266416b14be0dd4d04d7bbe09ccdee3be986238c7d08244` (`ops/releases/0.5.0-p4/au.tree.txt`):

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

Validate; run it until it reports version 0.5.0 (0x500), since the first run after a swap can report the old one:

```bash
auval -v aufx Frct SwLb
```

The VST3 is optional (Logic does not use it); its tree is `14b8a41180933200ac58b48df82e62389016052dc439eb8b4ab2433ccab7f548`:

```bash
ditto auditions/p4-candidate-0.5.0/VST3/FRACTURE.vst3 ~/Library/Audio/Plug-Ins/VST3/FRACTURE.vst3
```

## Rollback to 0.4.2-p3-glb (the approved P3 candidate)

With Logic closed, from the same checkout, where 0.4.2-p3-glb is preserved unchanged (checked against its record
while preparing this candidate):

```bash
rm -rf ~/Library/Audio/Plug-Ins/Components/FRACTURE.component && ditto auditions/p3-glb-candidate-20261215-0.4.2/AU/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/FRACTURE.component
```

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

```bash
auval -v aufx Frct SwLb
```

It prints `268f00a34bd2…` and auval reports 0.4.2 (0x402). If you installed the VST3, put back
`auditions/p3-glb-candidate-20261215-0.4.2/VST3/FRACTURE.vst3` (tree `4aaaa71c583b…`) the same way, or remove it.
Projects and user presets saved with 0.5.0 should open in 0.4.2 unchanged: no file under `src/` differs, so the state
format and the parameters are the same (inferred from the source; not tried in a host). The user presets live outside
the plug-in and are not touched by either install. Rollback further (0.4.0-p3, 0.3.1-presets) is in
[P3-GLB-AUDITION-CHECKLIST.md](P3-GLB-AUDITION-CHECKLIST.md).

## 1. Opening and the look

| # | Check | Try | Result |
|---|---|---|---|
| 1.1 | The pedal is the approved 0.4.2 pedal | At Front, compare with 0.4.2 from memory or its gate pictures: nothing in the pedal changed (measured: Front is identical to 0.4.2 to the pixel, all sizes) | |
| 1.2 | The loading state | Open the editor several times: header and footer at once, LOADING, the symbol light while the pedal loads, then black with the pedal's first frame (a 300 ms fade) | |
| 1.3 | All four sizes | Small, Medium, Large, X-Large from the size menu; on the Retina display and, if you have one, a non-Retina display | |
| 1.4 | Legibility and contrast | Header and footer text, menus and values at Small; the symbol against the backdrop in each view | |

## 2. Header

| # | Check | Try | Result |
|---|---|---|---|
| 2.1 | Input calibration | Set "0 dBFS =" to your interface's level; the reset returns it to the default | |
| 2.2 | The meter and OVER | Play: the reading follows your playing in dBu; a hard strum that clips the interface shows OVER (held 1.5 s) | |
| 2.3 | OUT | Drag up and down, Shift for fine, arrow keys, double-click for 0 dB; the sound's level follows | |
| 2.4 | Tooltips | Hover each control and header and footer item; Tab through them: the text, the position, nothing covered that you need | |

## 3. Presets and the footer

| # | Check | Try | Result |
|---|---|---|---|
| 3.1 | Navigation and recall | The ten factory presets from the menu and with `<` `>` on the pedal; each sounds and looks as before | |
| 3.2 | Modified | Turn a knob after recalling a preset: "(modified)" appears | |
| 3.3 | User presets | Save As, then Save after a change, Rename and Delete (it goes to the Trash); Cancel and Escape in each dialog | |
| 3.4 | Factory presets are protected | With a factory preset selected, Save, Rename and Delete are unavailable; Save As makes a user copy | |
| 3.5 | A long name | Save a preset with a long name: the menu ends it with `…`, the pedal's display with `...` | |

## 4. Camera

| # | Check | Try | Result |
|---|---|---|---|
| 4.1 | The four views | The view menu: Front, Right ¾, Left ¾, Rear ¾; each framed whole, nothing under the header or footer | |
| 4.2 | Free rotation | Drag the background in every direction, from Front and from a ¾ view: smooth, the pedal stays in the window, no jump when starting from Front, the tilt stops at 60° | |
| 4.3 | Back to Front | Double-click the background, ↺, or Front in the menu: exactly the approved Front | |
| 4.4 | Controls from any angle | In each ¾ view and after a rotation: turn knobs, flip toggles, press MODE, SEED / TAP, `<` `>` and the footswitch; tooltips appear on the control you point at | |
| 4.5 | A gesture ended from outside | With PITCH's automation in Touch or Latch, hold its knob and switch to another application (Cmd-Tab) before releasing: the gesture ends and the lane stops writing. A view chosen while a gesture is held ends it the same way (measured with scripted mouse input; hard to do by hand with one pointer) | |
| 4.6 | Keyboard focus | Tab to a control in a rotated view: the focus ring follows the control's outline | |
| 4.7 | The brighter metal at oblique angles | Accepted at P4.2; just confirm it does not bother you in use | |

## 5. Host behaviour

| # | Check | Try | Result |
|---|---|---|---|
| 5.1 | Automation moves the pedal | Record and play automation of PITCH, MIX, FREEZE and MODE with the editor open, in a ¾ view | |
| 5.2 | Views never change the sound | Change views and rotate while playing: no parameter moves, no automation is written | |
| 5.3 | State | Save a project with moved controls, a user preset, a non-default calibration, OUT and a size; reopen. Then open a project saved with 0.4.2 | |
| 5.4 | Open and close while playing | Open and close the editor ten times during playback, in different views: no click, no dropout | |
| 5.5 | Nothing drawn while idle | Leave the editor open in a ¾ view: no CPU or GPU climb in Activity Monitor | |

## 6. Several editors and memory

| # | Check | Try | Result |
|---|---|---|---|
| 6.1 | Two and four instances | Each editor shows its own state and its own view | |
| 6.2 | Memory | Activity Monitor with four editors open (4.83 GB measured outside a host; 0.4.2: 4.82 GB) | |
| 6.3 | Memory returns | Close all editors: the WebKit processes go away | |

## 7. The sound (musical reference)

| # | Check | Try | Result |
|---|---|---|---|
| 7.1 | Unchanged | Your usual phrases through a few factory presets: as 0.4.2 (no DSP change; the P0 reference test passes: it compares every render's digest with the approved reference) | |
| 7.2 | No audio effect of the editor | A dense preset at a 64-sample buffer with the editor open while rotating and dragging a knob: no dropouts | |

## Measured before the audition

Three kinds of result, kept apart. **Harness:** the WKWebView test harness (the real processor and editor in a test app,
macOS arm64), **not a DAW**. **Plug-in validation:** ctest and pluginval on this candidate. **DAW:** none yet; this
audition is the first.

| Check | 0.5.0-p4 | 0.4.2 |
|---|---|---|
| Memory, 1 / 2 / 4 editors at Front (harness; WebKit physical footprint) | 1.29 / 2.46 / 4.83 GB | 1.28 / 2.45 / 4.82 GB |
| A ¾ view instead of Front (harness) | at most 19 MB more | (no views) |
| Frames drawn while idle, in every view and after a rotation (harness) | 0 | 0 |
| Knob drag (harness benchmark) | 58 to 59 changes and frames a second | 57.7 to 59.7 |
| Rotation with real mouse input (harness) | 54 to 56 frames a second, median gap 17 ms, longest single gap 86 ms | (no rotation) |
| 3 s of host automation (harness) | 624 to 629 changes drew 82 to 83 frames | 670 changes drew 85 to 87 |
| 10 open/close cycles (harness) | the 3D page started in 3.0 to 3.1 s each time; no growth | no growth |
| Graphics context lost (harness) | recovers as 0.4.2 | |
| WebGL unavailable (harness) | the flat editor with its banner, every size | |
| Every control from five angled views, real mouse (harness) | 198 of 200 operations; the other 2 hit SIZE because NEXT is hidden behind it at that angle (correct) | |
| Presets: recall, modified mark, Save As, Save, Rename, Delete, factory and user apart, the 64-character limit (harness) | pass, every size | |
| Meter, OVER and the calibration, 8 cases (harness) | all as expected | |
| ctest (plug-in validation) | 5 of 5 | 5 of 5 |
| pluginval, VST3, strictness 10, on the archived bytes (plug-in validation) | SUCCESS | SUCCESS |
| CI on Linux, macOS and Windows (public flat editor only) | success | success |
| auval on the installed AU (plug-in validation) | pass, 0.5.0 (0x500); parameters as 0.4.2 | pass, 0.4.2 (0x402) |
| Logic (DAW) | this audition | approved |
