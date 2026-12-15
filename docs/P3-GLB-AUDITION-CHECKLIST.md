# P3 GLB audition checklist (candidate 0.4.2-p3-glb)

For the owner, with a guitar, in Logic Pro at 48 kHz with a 64-sample buffer, as for the earlier auditions. The editor
now lights the approved PBR GLB in real time; the sound, parameters, presets and state code are those of 0.4.0-p3
(no file under `src/` changed). What was measured before you, and on what, is in
the P3 GLB recovery record (private, not in this repository) sections 15, 17 and 18. Write a verdict in each Result cell; leave
untried items empty.

## Outcome: approved by the owner, 2026-12-15

The owner auditioned 0.4.2-p3-glb in Logic Pro (AU, four instances) and approved it. Verbatim:

> yeah overall i like where this is going; knobs and everything is smooth, cpu usage is good, tried with 4 instances.
> i also like the design; claude integrated the controls as part of the background which is nice. it does lack
> functionality, so we'll need to work on that. Also right now i can't change the view or rotate the pedal, but
> that's ok, we can work on that next.
> I approve this version!

Approved: the real-time PBR GLB architecture, its visual quality and its optimization. Left for P4 (the production
UX): the interface functionality the owner finds missing, camera view selection and pedal rotation. The owner gave
one verdict for the candidate; the Result cells below were not filled one by one.

**Installed since 2026-12-15** with the owner's authorization: the AU in `~/Library/Audio/Plug-Ins/Components` has
tree `268f00a34bd2…` (`ops/releases/0.4.2-p3-glb/au.tree.txt`); auval succeeded and reports 0.4.2 (0x402)
([auval-p3-glb-0.4.2.txt](evidence/auval-p3-glb-0.4.2.txt)); pluginval at strictness 10 passes on the installed AU
([pluginval-au-p3-glb-0.4.2.txt](evidence/pluginval-au-p3-glb-0.4.2.txt)). The sections below are kept as written
for the audition; candidates are kept in `auditions/` of the main checkout (not in Git).

**What is new since 0.4.1-p3-glb (which was never installed):** the renderer releases memory it held for nothing
(every picture byte-identical), the pedal's maps are the V4 set you approved subject to this audition (section 1.7),
and the editor shows its header, footer and LOADING while the pedal loads. Shadow maps and the 45 reflection probes
are as they were.

**Before the install.** The AU in `~/Library/Audio/Plug-Ins/Components` was still 0.4.0-p3 (tree `4228c037846b…`, checked
2026-12-15). The candidate has the same AU identity (`aufx Frct SwLb`), so installing it replaces 0.4.0 in Logic.
auval and Logic could not be run on this candidate before the install: your first auval run is part of the evidence.
The VST3 passed pluginval at strictness 10 by path; the AU shares every source with it.

**Know before installing:** one open editor uses about 1.3 GB of memory (0.4.1: 3.0 GB; 0.4.0-p3: 0.75 GB), four use
4.8 to 5.3 GB (0.4.1: 12.3 GB), and the pedal appears about 3 s after the window opens (0.4.1: 4.5 s; 0.4.0-p3: under
1 s), with the header, footer and LOADING on screen meanwhile. All measured outside a host (section 18).

## Install (only when you decide to)

From the checkout holding `auditions/`, with Logic closed. First check that the installed AU is 0.4.0-p3; it
prints `4228c037846b…`:

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

Replace it with the candidate:

```bash
rm -rf ~/Library/Audio/Plug-Ins/Components/FRACTURE.component && ditto auditions/p3-glb-candidate-20261215-0.4.2/AU/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/FRACTURE.component
```

Check the copy; it must print `268f00a34bd2…` (`ops/releases/0.4.2-p3-glb/au.tree.txt`):

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

Validate; run it until it reports version 0.4.2 (0x402), since the first run after a swap can report the old one:

```bash
auval -v aufx Frct SwLb
```

The VST3 is optional (Logic does not use it); its tree is `4aaaa71c583b…`:

```bash
ditto auditions/p3-glb-candidate-20261215-0.4.2/VST3/FRACTURE.vst3 ~/Library/Audio/Plug-Ins/VST3/FRACTURE.vst3
```

## Rollback to 0.4.0-p3

With Logic closed, from the main checkout (`fracture`), where 0.4.0-p3 is preserved:

```bash
rm -rf ~/Library/Audio/Plug-Ins/Components/FRACTURE.component && ditto auditions/p3-candidate-20261214/AU/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/FRACTURE.component
```

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

```bash
auval -v aufx Frct SwLb
```

It prints `4228c037846b…` and auval reports 0.4.0 (0x400). If you installed the VST3, put back
`auditions/p3-candidate-20261214/VST3/FRACTURE.vst3` the same way or remove it. Projects and user presets saved with
0.4.2 should open in 0.4.0 unchanged (inferred: no file under `src/` differs, so the state format and the parameters
are the same; not tried). Rollback further (0.3.1-presets) is
in [P3-AUDITION-CHECKLIST.md](P3-AUDITION-CHECKLIST.md).

## Rollback to 0.4.1-p3-glb (the full-resolution maps, without this pass's changes)

Only if the V4 maps are refused but the GLB editor is wanted: with Logic closed, from this checkout. It prints
`f01da74c9a35…` and auval reports 0.4.1 (0x401). It brings back 3.0 GB per editor and the 4.5 s dark window.

```bash
rm -rf ~/Library/Audio/Plug-Ins/Components/FRACTURE.component && ditto auditions/p3-glb-candidate-20261215/AU/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/FRACTURE.component
```

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

```bash
auval -v aufx Frct SwLb
```

All three candidates are kept and were checked against their recorded trees on 2026-12-15: 0.4.2
(`auditions/p3-glb-candidate-20261215-0.4.2/`), 0.4.1 (`auditions/p3-glb-candidate-20261215/`), both in this
checkout, and 0.4.0-p3 (`auditions/p3-candidate-20261214/` in the main checkout, and installed).

## 1. The pedal, as rendered in Logic

| # | Check | Try | Result |
|---|---|---|---|
| 1.1 | It is the approved V03 pedal | Open the editor at 720 px beside the Phase B.1 demo or the V03 front render: metals, knob inserts, paint, print, LEDs, shadows | |
| 1.2 | The paisley relief at 1x (accepted provisionally: it reads stronger than the Gate 4 reference) | On a non-Retina display, or the 620 and 720 px sizes; then on the Retina display | |
| 1.3 | All four sizes | 620, 720, 840, 980 px from the size menu: sharp, nothing stretched while it changes | |
| 1.4 | A window moved between displays | Drag the editor from the Retina display to an external one and back | |
| 1.5 | The preset display | Ten factory names with `<` `>`; a name longer than 15 characters ends in `...` | |
| 1.6 | Mode LED and bypass LED | MODE through its four colours; footswitch on and off | |
| 1.7 | **The V4 maps (your approval is subject to this)** | At 980 px on the Retina display: the spun caps (1024 px maps), the paisley relief, knob skirts, jacks and nuts, and the typography, against the reference pictures sent with the gate report or the Phase B.1 demo. The known difference is at 3x magnification only, which the editor cannot show | |

## 2. Handling

| # | Check | Try | Result |
|---|---|---|---|
| 2.1 | Knobs follow the pointer smoothly | Drag each big knob and a trim slowly and fast; shadows and reflections move with them | |
| 2.2 | Toggles, buttons and the footswitch move | AUTO GAIN, SEED CONT., FREEZE; MODE, SEED / TAP held and released; `<` `>`; BYPASS | |
| 2.3 | Nothing drawn while idle | Leave the editor open and untouched: no fan, no CPU or GPU climb in Activity Monitor | |
| 2.4 | Opening time and the loading state | Open the editor several times: the header, footer and a pulsing LOADING at once, the pedal after about 3 s (measured outside a host). Acceptable? For about 0.1 s the size menu shows 620 px and the preset menu is empty | |

## 3. Host behaviour (unchanged code; confirm in Logic)

| # | Check | Try | Result |
|---|---|---|---|
| 3.1 | Automation moves the pedal | Record and play automation of PITCH, MIX, FREEZE and MODE with the editor open | |
| 3.2 | Preset recall | Factory presets from the menu and Logic's own preset menu; save, rename and delete a user preset | |
| 3.3 | State | Save the project with moved controls, a user preset, a non-default calibration and OUT trim; reopen | |
| 3.4 | Calibration and output trim | The "0 dBFS =" menu and OUT, as in 0.4.0-p3 | |
| 3.5 | The licence button | FREE opens its provisional panel; nothing is enforced | |
| 3.6 | Open and close while playing | Open and close the editor ten times during playback: no click, no dropout | |

## 4. Several editors and memory

| # | Check | Try | Result |
|---|---|---|---|
| 4.1 | Two instances, both editors open | Each shows its own state; turn a knob in one | |
| 4.2 | Four editors | Open four: Logic stays responsive; note memory in Activity Monitor (4.8 to 5.3 GB was measured outside a host) | |
| 4.3 | Memory returns | Close all editors: the WebKit processes go away | |
| 4.4 | Is 1.3 GB per editor acceptable? | The 1 GB and 4 GB targets were not reached; what is left is maps 445 MB, the glass pass 237, probes 179, the drawing buffer 151 and shadow maps 130 (section 17.10). Going lower costs the look (1024 px shadow maps, shared probes) or a new texture format | |

## 5. The sound (musical reference)

| # | Check | Try | Result |
|---|---|---|---|
| 5.1 | Each factory preset sounds as approved | Step through the ten; play your usual phrases | |
| 5.2 | No audio effect of the editor | A dense preset at a 64-sample buffer with the editor open and a knob being dragged: no dropouts, the CPU meter as in 0.4.0-p3 | |
| 5.3 | A project saved with 0.4.0-p3 opens as it was | Same sound, calibration and trim | |
