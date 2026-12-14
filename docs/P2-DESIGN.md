# P2 production design: Blender master v01

Status (2026-12-13): **v01 for the owner's review**, the brief's acceptance gate. Nothing here changes the plug-in:
no DSP, preset or default changes, no editor or JUCE UI work, and the installed audition candidate (0.3.1-presets) is
untouched.

## Where the design lives

- The Blender master, its build and render scripts, the new components, the renders and the QA evidence live in the
  owner's private Blender workspace, outside this repository. They reuse parts of private Shortwav Labs work (the
  house pedal master's enclosure, knobs, footswitch, LED, jacks, studio and paisley generator, and one mini toggle
  from another private project, read only, under a one-task owner exception), and the outbound licence is not yet
  confirmed ([LICENSING.md](LICENSING.md)). They are not committed until the owner decides what may be published; the
  full provenance and reuse inventory is kept with them.
- This repository holds the decisions, the control mapping ([design/p2-mapping-v01.json](design/p2-mapping-v01.json)),
  the mode-LED colour evidence, the differences from the concept and the QA summary.
- Concept reference: the owner's image attached to the P2 brief, sha256
  `66cf1bc43907d45e451d54f50737148ec6b4cb006eaeabc617fa93f0e1c9ad76` (1322 x 1190, not committed).
- Skills used: guitar-gear-modeling, guitar-gear-materials, guitar-gear-qa, guitar-product-render, from
  shortwavlabs/agent-skills `68827dc381aef4105cb9feffc297ca3b4475d00d`. Blender 5.2.1, Cycles (Metal).

## Design decisions

| Area | Decision |
|---|---|
| Enclosure | The house pedal master's shell at twice its width: 120 x 112 mm, 34 mm to the top face; height, depth, 1.5 mm bevel and boolean construction unchanged |
| Layout | One layout table (positions, sizes, labels, IDs, defaults) drives cutters, parts, labels, paisley keep-outs, rig and mapping. Horizontal positions follow the concept stretched to 120 mm; rows re-spaced for 20 mm knobs after the top logo was removed |
| Knobs | Six primary house-master knobs (20 mm); MIX and REVERB are the same assembly scaled 0.68 (knob, insert, shaft, bushing, nut and washer together, so nothing intersects) |
| Trim pots | New: black, 24-flute knurl, 7.4 mm skirt, 4.9 mm tall, white index, satin washer; zero tick above, `-` and `+` below; +/-150 degrees about the shaft |
| Toggles | Mini toggles (geometry from the private project above, pristine nickel and chrome): lever left = OFF, right = ON, +/-16 degrees about the pivot |
| Push buttons | New momentary: 9.4 mm collar, 7.0 mm domed cap, 1.2 mm travel, pressed and released states |
| Preset display | New: 37 x 8 mm bezel, 34 x 5.6 mm dark window, emissive text, `<` and `>` keys (0.6 mm travel). "DEGRADED MEMORY", the longest factory name, is 31.8 mm wide and fits with 1.1 mm each side |
| Mode LED | The house master's 5 mm LED with four addressable lens and die materials, colours below; default Digital (cool white) |
| Bypass | The house master's footswitch and red LED near the lower right of the pink stripe; LED lit while bypass is false |
| Jacks, DC | The house master's jacks on the sides (input right, output left), DC at the rear centre. No CV sockets |
| Stripes | Ivory base with teal and pink stripes and a narrow ivory gap, leaning 8.4 degrees (stripe coordinate x - 0.147 y), offset right. One satin powder-coat graph colours the shell and the paisley skin from the same enclosure-space mask, so stripes stay continuous across the relief and wrap the faces |
| Paisley | The house master's generator, unchanged, given FRACTURE's top, keep-outs for every control, label and display, and a 0.075-0.18 mm cove relief; 1614 strokes; continuous across the stripes; no frame line |
| Typography | The house master's font and conventions (Blender's built-in Bfont Regular, centred, 1.15 spacing, 2.6 / 2.0 / 1.7 mm). FRACTURE wordmark 5.47 mm with 2.4 tracking, GRANULAR TEXTURE between rules. No top title or logo (owner correction) |
| Palette | Tuned once against the concept: ivory `#DFD5C5`, teal `#5B8683`, pink `#CB5774` (in the final front view teal and pink render within about 5 sRGB levels of the concept's flat patches; ivory has the concept's warmth but renders 4 to 17 levels brighter where the key light is strongest); grey `#85888C` (studio ground), black `#222326` (print), silver `#C4C7CA` (metal). Brief starting values: ivory `#F0EDE4`, teal `#36A8AD`, pink `#D84F86` |
| Finish | Pristine, no wear |
| Pose | Renders show the plug-in defaults: knobs at their default values, SEED CONT. ON, AUTO GAIN and FREEZE OFF, bypass LED lit, mode LED Digital, "FRACTURE" on the display |

## Control inventory and mapping

Every parameter ID in `src/plugin/PluginProcessor.cpp` appears exactly once; none is added, removed, renamed or
repurposed. Positions are mm from the top-face centre (+X right, +Y toward the DC edge). Rotary rest angle =
150 - 300 x default (degrees, about the shaft, positive anticlockwise seen from above; glTF: Y, sign -1).

| Blender node | Parameter | Kind | Label | x, y (mm) | Range / states | Default |
|---|---|---|---|---|---|---|
| `CTRL_DENSITY_ROTATE` | `density` | knob | DENSITY | -40.4, 32.0 | -150 to +150 deg | 0.90 |
| `CTRL_TIME_ROTATE` | `time` | knob | TIME | -4.0, 32.0 | -150 to +150 deg | 0.20 |
| `CTRL_SIZE_ROTATE` | `size` | knob | SIZE | 32.7, 32.0 | -150 to +150 deg | 0.55 |
| `CTRL_SHAPE_ROTATE` | `shape` | knob | SHAPE | -40.4, 6.8 | -150 to +150 deg | 0.40 |
| `CTRL_PITCH_ROTATE` | `pitch` | knob | PITCH | -4.0, 6.8 | -150 to +150 deg | 0.50 |
| `CTRL_FEEDBACK_ROTATE` | `feedback` | knob | FEEDBACK | 32.7, 6.8 | -150 to +150 deg | 0.30 |
| `CTRL_MIX_ROTATE` | `mix` | knob x0.68 | MIX | -37.8, -15.2 | -150 to +150 deg | 0.60 |
| `CTRL_REVERB_ROTATE` | `reverb` | knob x0.68 | REVERB | -15.9, -15.2 | -150 to +150 deg | 0.30 |
| `CTRL_TIME_RANDOM_ROTATE` | `timeRandom` | trim | TIME RND | -22.2, 27.0 | -150 to +150 deg, centre detent | 0.5 (off) |
| `CTRL_SIZE_RANDOM_ROTATE` | `sizeRandom` | trim | SIZE RND | 14.35, 27.0 | as above | 0.5 |
| `CTRL_SHAPE_RANDOM_ROTATE` | `shapeRandom` | trim | SHAPE RND | -22.2, 1.8 | as above | 0.5 |
| `CTRL_PITCH_RANDOM_ROTATE` | `pitchRandom` | trim | PITCH RND | 14.35, 1.8 | as above | 0.5 |
| `SWITCH_AUTOGAIN` | `autoGain` | toggle | AUTO GAIN | -43.5, -34.0 | OFF = false, ON = true | OFF |
| `SWITCH_SEEDMODE` | `seedMode` | toggle | SEED CONT. | -24.8, -34.0 | ON = Continuous (0), OFF = Gated (1) | ON |
| `SWITCH_FREEZE` | `freeze` | toggle | FREEZE | -7.3, -34.0 | OFF = false, ON = true | OFF |
| `BTN_MODE_PRESS` | `quality` | momentary | MODE | -0.5, -16.6 | each press: quality = (quality + 1) % 4 | Digital |
| `BTN_SEED_PRESS` | `seed` | momentary | SEED / TAP | 10.6, -34.0 | as the native editor, below | released |
| `BTN_BYPASS_PRESS` | `bypass` | footswitch | BYPASS | 36.0, -31.0 | latching: each press toggles | false |
| `BTN_PRESET_PREV_PRESS` | none (action) | key | `<` | -24.0, 47.8 | editor `stepPreset (-1)` | |
| `BTN_PRESET_NEXT_PRESS` | none (action) | key | `>` | 24.0, 47.8 | editor `stepPreset (1)` | |

| Indicator | Source | States |
|---|---|---|
| `LED_MODE` | `quality` | Digital, Vintage Digital, Clean Tape, Dirty Tape: lens and die materials `MAT_LED_MODE_{DIE,LENS}_<STATE>` |
| `LED_BYPASS` | `bypass` | lit while bypass is false; `MAT_LED_RED_DIE_OFF` when bypassed |
| `DISPLAY_PRESET` / `GG_DISPLAY_Text` | current preset | the recalled preset's name; default FRACTURE |

- SEED / TAP follows `src/plugin/PluginEditor.cpp:38-50`: a press sets `seed`, first switching `seedMode` from
  Continuous to Gated; release clears `seed`; a hold of 4000 ms or more returns to Continuous. The SEED CONT. toggle
  must therefore follow `seedMode` when the button changes it (see [DSP-BEHAVIOR.md](DSP-BEHAVIOR.md) section 6).
- Presses move the cap down by its travel (`press_offset`); toggles rotate about the pivot's local Y.
- Each node also has a `HIT_*` proxy (material `HIT_INVISIBLE`, hidden from renders). `PEDAL_ROOT` is the single root.
- The machine-readable form, with assemblies, offsets and the display geometry, is
  [design/p2-mapping-v01.json](design/p2-mapping-v01.json).

## Mode-LED colours (evidence)

From the upstream eurorack firmware at the pinned revision `f4cfa7697095a28d292bff758beb51deb49b5a86`, the
module's own UI, which this repository does not vendor:

- `beads/ui.cc:139-144`: `media_palette_` = {128, 0, 48}, {255, 144, 0}, {0, 255, 192}, {192, 192, 208}.
- `beads/dsp/processor.h:58-63` (vendored here): index 0 = Dirty Tape, 1 = Clean Tape, 2 = Vintage Digital,
  3 = Digital. `src/engine/beads_core.cpp:32-40` maps FRACTURE's qualities to these by name.
- `beads/ui.cc:189-192`: the RGB LED shows `media_palette_[state.media]`.
- `beads/ui.cc:417`: a press sets `media = (media + 3) % 4`, which in FRACTURE's order (Digital, Vintage Digital,
  Clean Tape, Dirty Tape) is `quality = (quality + 1) % 4`.
- `beads/drivers/leds.cc:160-163`: the three RGB channels are inverted for a current sink and dimmed by the same
  shift, so the hue shown is the palette's.

| Quality | sRGB |
|---|---|
| Digital (default) | 192, 192, 208: cool white |
| Vintage Digital | 0, 255, 192: mint |
| Clean Tape | 255, 144, 0: amber |
| Dirty Tape | 128, 0, 48: crimson |

## Differences from the concept

1. **Width.** The concept's top measures about 107 x 112 mm; the brief's 120 mm (twice the house master) stretches the
   horizontal spacing by about 1.12.
2. **Knob size.** The concept's knobs are about 16.4 mm; the house master's are 20 mm, so the rows are re-spaced and the
   knob labels sit lower.
3. **Mode LED.** The concept shows teal; the default (Digital) is cool white per upstream, and teal-like mint is
   Vintage Digital.
4. **Legend.** The concept's "VINTAGE" is kept on the panel; the plug-in's choice is "Vintage Digital".
5. **SEED CONT.** ON is choice 0 (Continuous), the default; the toggle's ON is not the parameter's higher value.
6. **Knob pose.** The concept shows every knob at 12 o'clock; the renders show the plug-in defaults.
7. **Removed.** SHORTWAV LABS title and logo (owner correction); the concept has no 9V DC, IN or OUT legends and
   v01 has none either. The paisley frame line is not used.
8. **Paisley.** The house master's damask generator: denser small motifs with fewer large paisleys than the concept,
   kept subtle; the relief is moulded into the coat, so it takes the stripe colours.
9. **Typography.** The house master's lighter built-in font instead of the concept's heavier sans, as the brief asks.
10. **Finish.** Pristine; the concept also shows no wear.
11. **Display.** Text set in the same font in capitals (FRACTURE, DEGRADED MEMORY); the concept shows a dot-matrix
    face.

## QA summary

Result: **PASS WITH NOTES** (guitar-gear-qa ledger kept with the master; final images inspected one by one).

- Automated, on the final master: 23 of 23 checks pass. They cover the inventory (every ID once), the rig (nodes,
  hit proxies, pivots on the shaft axes, rest angles equal to the defaults, single root), the materials (no wear, no
  missing images, no empty slots), naming, ground contact and caps clearing the shell, and motion: every rotary at five
  angles, every press and both toggle states clear the shell.
- Export readiness: a trial GLB without the paisley skin keeps every rig node and its `parameter_id` extras (252
  nodes, 6.1 MB). The relief itself (1.19 M vertices) is NOT CHECKED for runtime use: it needs a baked normal map in
  the integration task.
- Paisley: the generator reproduces the house master's skin exactly when given its inputs; on FRACTURE it fills between
  every control and runs unbroken across both stripes.
- Spacing: the closest control pair is the MODE button and its LED (1.7 mm, deliberate); controls stay at least 8.1 mm
  from the panel edge; no label touches a control.
- Fixed during QA: the hero angle hid the preset name (re-aimed); the top camera rendered upside down; close-ups hid
  their labels; unused LED-state materials were dropped on save; a leftover source material name.
- Remaining (Low): paisley faint square-on and at grazing light; ivory brighter than the concept under the key light;
  spun knob inserts (MIX, REVERB, SHAPE) and the toggle nuts read near-white in the square-on view, and most inserts
  mirror the key softbox in the secondary 3/4 views; Clean Tape reads peach-amber through the diffused lens; the
  secondary 3/4 view clips the end of the preset name.

## Open decisions for the owner

- Approve or adjust the tuned palette (the brief's values are starting points).
- Mode LED default: keep upstream cool white for Digital, or depart from upstream to match the concept.
- What may be published (Blender master, renders, components) once the licence is confirmed.
