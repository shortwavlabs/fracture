# P2 production design: Blender masters v01, v02 and v03

Status (2026-12-14): **v03 approved by the owner.** The **v03 final** is that approved master plus the two cosmetic
changes the owner requested with the approval. It is up for final review and merge authorization
([v03 final](#v03-final-2026-12-14)).
- The owner reviewed v01 (a sound foundation, not yet visually approved) and v02 (a substantial improvement; the design
  direction works).
- v01, v02 and the approved v03 master are kept unchanged.

Nothing here changes the plug-in: no DSP, preset or default changes, no editor or JUCE UI work, and the installed
audition candidate (0.3.1-presets) is untouched.

## Where the design lives

- The Blender master, its build and render scripts, the new components, the renders and the QA evidence live in the
  owner's private Blender workspace, outside this repository. They reuse parts of private Shortwav Labs work (the
  house pedal master's enclosure, knobs, footswitch, LED, jacks, studio and paisley generator, and one mini toggle
  from another private project, read only, under a one-task owner exception), and the outbound licence is not yet
  confirmed ([LICENSING.md](LICENSING.md)). They are not committed until the owner decides what may be published; the
  full provenance and reuse inventory is kept with them.
- This repository holds the decisions, the control mappings ([design/p2-mapping-v01.json](design/p2-mapping-v01.json),
  [design/p2-mapping-v02.json](design/p2-mapping-v02.json), [design/p2-mapping-v03.json](design/p2-mapping-v03.json)),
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
  angles, every press and both toggle states clear the shell. **Correction (v02 QA):** these clearance and motion
  checks matched object-name prefixes that do not exist for the trims, buttons and keys, so in v01 they covered only
  the eight knobs. The v02 checks cover all 16 parts (see the v02 section).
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

## v02 refinement (2026-12-13)

The owner reviewed v01: a sound foundation, not yet visually approved. v02 refines it without redesigning the pedal.
It is built from the hash-checked v01 master, which is kept unchanged as the baseline. Same scope as v01: Blender only,
no DSP, preset, parameter, JUCE or binary change. Machine-readable mapping:
[design/p2-mapping-v02.json](design/p2-mapping-v02.json): v01's inventory, IDs, pivots, defaults and layout, with the
Doto display lattice, the nav-key markings and a `v02_changes` list. The private ledger, `QA_v02.md`, is kept with
the master.

### Order of work and what lighting alone solved

Lighting came first, studied on the **unmodified v01 master**, with one variable family per candidate and identical
geometry, materials, cameras and poses. Region statistics were measured on the knob inserts, toggle nuts and clear
paint. Another private Shortwav Labs project was inspected read-only as a lighting reference: it uses the same house
studio rig as v01, so "reuse its lighting" means keeping that rig and adapting it to FRACTURE's 120 mm top.

Chosen rig changes:

- Key, fill and rear strip moved 1.6 times further from the body centre, 1.6 times larger and 2.56 times brighter, so
  the highlight spans the 120 mm top.
- HDRI rotated 90 degrees.
- Exposure -0.28 -> -0.40.
- Fill at half energy.

Rejected candidates: moving or dimming the hardware scrim (no effect on the inserts), stronger HDRI (flattens),
exposure -0.55 (dull ivory), an overhead black flag (no effect), and no fill (dark mirror inserts).

| v01 finding | Lighting alone | Remaining cause and v02 fix |
|---|---|---|
| Toggle nuts near-white | Solved: clipped fraction 0.40 -> 0.04 | none |
| Paisley weak | Solved: relief contrast on ivory about 3x (sd 2.4 -> 7.7), stripes +30-50 % | none (generator unchanged) |
| Knob inserts white | Solved in the two hero 3/4 views: the white discs were the fill's reflection (fill off: insert mean 203 -> 62); square-on improved, worst insert 100 % -> 49 % clipped; not solved in the rear 3/4 and catalog top views, which were not tuned (as in v01) | a material study (base, roughness, anisotropy) found that the variants which clip less also erase the spun machining or darken the inserts into mirrors, so the house spun-aluminium material is unchanged; knob angle has no effect on the rotationally symmetric finish. Remaining: MIX reads bright square-on (Low, owner option) |
| Flat tops look curved | Not solved | trims and keys: normals (a chamfer face tilted under the sharp-edge threshold shaded the flat top as a dome); buttons: geometry (crowned top, rounded shoulder) |
| Generic black plastic | Not solved | two-node materials replaced by the house molded microtexture at satin levels |
| Pastel mode LED | Not solved | lens surface emission over a weakly tinted volume |

### Changes

| Area | v02 |
|---|---|
| Trim pots | Flat top (0.15 mm bevel, sharp-split); 8.0 mm tall, chosen against 6.8 and 9.2 mm (v01 4.5 mm); skirt 7.9 mm across (v01 7.4), grip 7.2 mm, still about 40 % of the main knobs; 36-flute knurl fading into smooth skirt and cap bands; 8 mm washer, 6 mm hex nut, bushing; white index and centre-zero tick kept; molded black. Rig, pivots, rest angles unchanged; hit proxies 6.0 -> 9.0 mm tall |
| Push buttons | Flat 7.2 mm cap with a 0.25 mm bevel and a skirt that slides over the bushing (0.5 mm shadow gap released); washer, 8 mm nut and threaded bushing replace the v01 collar; satin molded plastic; 1.2 mm travel and pressed/released states kept; hit proxies 6.0 -> 7.2 mm |
| Preset display | **Doto** Medium (static wght 500 instance of the variable font, OFL-1.1, upstream commit `1c587f2`, file hash pinned in the private provenance) on a 5 x 7 dot lattice, 0.36 mm pitch, 15 cells; every factory name lands on the dot grid (checked for all ten); bezel, 0.5 mm glass, recessed near-black panel, faint unlit dot grid, controlled emission; window 34.4 x 6.0 mm in the same 37 x 8 mm bezel. DEGRADED MEMORY: 31.9 mm of ink. Doto is used for the display only; enclosure markings keep the house typography |
| Nav keys | Flat cap; satin molded plastic; printed chevrons (0.42 mm ivory line) replace the text glyphs and travel with the key; 0.6 mm press kept |
| Mode LED | Colour states: no lens surface emission; colour from a strongly tinted lens volume, the tint softened so emitter and lens together land on the palette hue (lens hues measured on the final renders 161.7 / 33.2 / 337.5 degrees, against the palette's 165.2 / 33.9 / 337.5; a first v02 recipe read about 20 degrees too close to pure green and red, and was replaced after measuring the final renders); emitter at full saturation. Digital: a clear lens over a white die read unlit, so it has a faint near-neutral cool-white lens glow. Mapping and colours unchanged. The mapping file records the study-preview measurement (161.5 / 33.1 / 337.6); the final renders measure the values above |
| Wear | The house wear technique at its subtlest level, on production parts only (component masters stay pristine). Paint: edge wear, abrasions and 15 small chips (about 1-1.5 mm, bare aluminium with a fractured rim), one paint coat so the same on ivory, teal and pink (a chip on the pink stripe's rear edge shows in the rear 3/4 view). Metal: fine scratches and polish on inserts, nuts, jacks and the footswitch cap; nickel, chrome and brushed aluminium stay distinct. Plastic: restrained polish and micro-scratches. No dirt or corrosion. The wear reads in close-ups only; at hero and plug-in size the pedal looks unworn apart from that one rear chip |
| Unchanged | 120 x 112 mm enclosure, layout and hierarchy, palette, stripes, paisley generator and keep-outs, house typography, FRACTURE wordmark and subtitle; no logo or title; every parameter ID, node, pivot, rest angle, press offset and default. Hit proxies keep their IDs and positions; the trim and button proxies were made taller (above) to cover the taller parts |

### QA (v02)

Result: **PASS WITH NOTES**. Every final image was inspected (per-image ledger in the private `QA_v02.md`).

- Automated: 33 of 33 checks pass. These are the 23 v01 checks plus: flat tops shade flat; hit proxies cover the
  taller parts; all ten names on the lattice; Doto file in use; LED lens emission only on Digital, and faint; printed
  arrows; wear on production parts only, linked per object.
- **Correction to the v01 QA summary.** v01's "caps clear the shell" and motion checks matched object-name prefixes
  that do not exist for the trims, buttons and keys, so they covered only the eight knobs. v02 checks all 16 parts,
  also against the paisley skin. That caught pressed nav keys entering the skin, now fixed.
- Export readiness: the trial GLB keeps every rig node and its extras (266 nodes).
- Renders: v01 vs v02 lighting on the v01 master; front ortho; catalog top; both heroes; rear; trim top and side
  macros; buttons released and pressed; display close-ups and all ten names; the four LED states; paint-chip,
  metal-scratch and paisley close-ups; the front view at plug-in sizes.
- Fixed during v02 QA: pressed nav keys entering the paisley skin; paint chips too small to read; a button stem that
  read as a mushroom; a display macro that cropped DEGRADED MEMORY; mode-LED hues measured about 20 degrees off the
  palette and an unlit-looking Digital (re-rendered the full set after the fix).
- Remaining (Low): the MIX insert reads bright square-on (a calmer, measured material option exists, at some cost to
  the spun look); inserts read white in the rear 3/4 and catalog top views, which were not tuned (as in v01); the
  wear reads only in close-ups; the secondary 3/4 view still clips the end of the preset name (as in v01).
- Info: the Cycles closure warning and the exporter's empty-mesh warnings appear on the unmodified v01 master too;
  the runtime GLB still needs the paisley and wear baked to textures in the integration task.

### Open decisions for the owner (v02)

- Visual acceptance of v02.
- Optional coloured legend dashes (rendered for review, not in the master).
- The MIX insert square-on: keep the house spun finish, or take the calmer measured option.
- Wear strength: the subtle level reads only in close-ups; the next level up would show at product distance.
- Plug-in display size: the current editor is 820 x 504 and P2 has not fixed one. The plug-in-size renders assume a
  504 px square view of the pedal (and 2x).
- The v02 brief settled the LED default: Digital stays cool white. The earlier palette and publication decisions stand.

## v03 realism pass (2026-12-14)

Later the same day, the owner approved v03; the top-face kick chips were then removed and the legend dashes coloured
(see [v03 final](#v03-final-2026-12-14)).

The owner reviewed v02. Two areas needed attention:
- the MODE and SEED / TAP push buttons had regressed, and their exposed metal mounting hardware is not wanted;
- the pedal needed more convincing wear.

v03 changes only those two. It is built by script from the hash-checked v02 master; v01 and v02 are unchanged.
Everything else is v02: enclosure, layout, stripes, palette, paisley, lighting, trims, preset navigation, display,
LED mapping and typography. There is no DSP, preset, parameter, JUCE or binary change.

Machine-readable mapping: [design/p2-mapping-v03.json](design/p2-mapping-v03.json). It keeps v02's inventory, IDs,
pivots, defaults and layout, and adds a `v03_changes` list: button construction and hit heights, button materials, wear
levels and per-object wear values. The private ledger, `QA_v03.md` and `CHANGELOG_v03.md`, is kept with the master.

### Push buttons

| Area | v02 | v03 |
|---|---|---|
| Construction | Flat cap over a nickel washer, 8 mm hex nut and threaded bushing | All black molded plastic, in the v01 construction and silhouette. A 9.4 mm collar (1.2 mm flange, 0.4 mm rounded top edge, slight draft) and a 6.9 mm flat cap (0.3 mm rim radius, shades flat), with a 0.2 mm shadow gap. The mounting hardware is under the panel: no nut, washer, bushing or ring is visible |
| Material | House molded microtexture at satin | Restrained satin, chosen from four candidates rendered under identical conditions: roughness 0.40 (cap) and 0.34 (collar), 30 um mold grain, small broad roughness variation, molded edges slightly smoother. The wear pass adds faint finger polish and fine scratches; the top reads flat. No gloss, no metal |
| Motion | 1.2 mm travel | Unchanged: travel, press nodes, pivots and IDs. Hit proxies back to v01's 6.0 mm (v02: 7.2) |
| Reuse | | New component `BUTTON_MOMENTARY_MOLDED`, the same for both buttons |

The construction follows the common panel-mount molded momentary pattern. No photo reference was needed, and none was
fetched.

### Wear

This is not a global intensity increase. Each material family has its own values, and marks are placed where a played
pedal is handled.

- **Paint:**
  - 40 chips (v02: 15) on corners, bevels and both stripes, including five top-face kick chips on the front and right
    perimeter.
  - The chips expose dull die-cast aluminium. v02's exposed-metal recipe caught the key light and read as white paint.
  - A new top-face layer of eight scrapes, scuffs and cable drags by the footswitch and jacks. They cross ivory, teal
    and pink, break at the paisley grooves and skip the labels.
- **Metal:**
  - The footswitch cap gains a second, longer scratch family.
  - The knob inserts get more scratches, with the spun machining kept.
  - The jack, toggle and footswitch nuts get a mounting-hardware layer (grime-lined scratches, burnished hex corners),
    and so do the washers under the toggles and the footswitch.
  - The distinct finishes are kept.
- **Plastic:** subtle polish, fine scratches and rubbed rims on knobs, trims, buttons and nav keys. Predominantly matte.

### QA (v03)

Result: **PASS WITH NOTES**. Every final image was inspected (per-image ledger in the private `QA_v03.md`).

- **Automated checks:** 39 of 39 pass: the 33 v02 checks plus six for the buttons.
  - Each button is exactly a molded collar and cap, with no metallic material.
  - The cap clears its collar, released and pressed.
  - The collars seat on the panel without cutting into the shell.
  - The released cap stays inside the bore.
  - The hit proxies are at 6.0 mm.
- **Data diff, v02 to v03:** no base material changed. Scene, world, lights, cameras and colour management are
  identical.
- **Trial GLB:** every rig node and its extras are kept (262 nodes; v02 had 266, less 6 hardware parts plus 2 collars).
  Display visibility is identical to v02.
- **Renders** (same camera, lighting, exposure and pose in every pair; v01 under the v02 rig):
  - push buttons in v01, v02 and v03 side by side;
  - button macros, and the pressed and released states;
  - v02 and v03 wear in 13 matched views, plus 1:1 crops of the jack, toggle and footswitch hardware;
  - front ortho, catalog top, both heroes and rear;
  - plug-in size.
- **Correction during QA.** The first v03 set was rendered in full. Its inspection found two gaps: the wear was not
  perceptible at plug-in size (only 1-px flecks), and the toggle nuts read unworn.
  - A render test showed that the hardware layer's density is threshold-like.
  - One bounded second pass fixed both, with top-face kick chips and per-object hardware values (toggles and jacks up,
    footswitch slightly down).
  - A third candidate, broad shoe-burnish zones, was invisible and dropped.
  - The first set is kept privately as superseded.
- **Plug-in size (504 px, assumed as in v02):** outside the button and hardware areas, 0.54 % of the painted pixels
  in the front view (0.44 % in the hero) change from v02 by more than 8 levels, all of them chips and scrapes.
  - Wear is perceptible as small chips on the front and right edges and a worked footswitch, and is not distracting.
  - The fine wear (scratches, scuffs, plastic polish) is physically sized and shows at 2x and in close-ups.
- **Remaining (Medium):** the five top-face kick chips, checked at 1:1, are grey but flat, with a speckled rim. In
  close-ups they read as patches rather than fractured chips, while the edge chips read correctly. They are what makes
  the wear read at plug-in size. The pass was bounded to one round, so they were not re-tuned.
- **Remaining (Low):**
  - The fine wear does not resolve at 1x.
  - The jack nut marks are subtle even at 1:1.
  - Pot and trim nut wear levels were raised, but no view isolates them.
  - Inherited from v02: the MIX insert reads bright square-on; inserts read white in the rear 3/4 and catalog top views;
    the secondary 3/4 clips the end of the preset name.

### Open decisions for the owner (v03)

Closed by the owner on 2026-12-14: see [v03 final](#v03-final-2026-12-14).

- Visual acceptance of v03.
- **Top-face kick chips:** keep them, refine them (a sharper rim and darker floor, like the edge chips), or drop them.
  The first v03 set, kept privately, is the comparison without them.
- **Wear at plug-in size.** At 1x, v03 reads as a few edge chips and a worked footswitch. Making the fine wear read at
  1x would mean exaggerating it. The alternative is to decide it in the runtime bake.
- **Still open from v02:** the MIX insert square-on, the coloured legend dashes and the plug-in display size. The
  earlier palette and publication decisions stand.

## v03 final (2026-12-14)

The owner approved v03 as rendered, after reviewing all 30 final renders (master sha256 `b2dd45b0…100b`). The same
message closed the remaining visual questions. The final master (sha256 `9391db39…5a1d`) is that approved master plus
exactly the two changes requested, made by a script that opens only the hash-checked v03 master. The approved master,
its renders and its evidence are unchanged. The owner has not yet seen the two changes rendered.

Machine-readable mapping: [design/p2-mapping-v03.json](design/p2-mapping-v03.json), now the final. Its `version` is
`v03-final`, and it adds:
- a `v03_final_changes` list (the two changes, with the dash colours and the outline);
- an `editor` block (the integration target below).

The reviewed v03 mapping is in this branch's history.

### Owner decisions

| Decision | Final |
|---|---|
| Remove the five flat-looking top-face kick chips; keep all other v03 wear | Done. The chip mask activates the first N of its 40 chips, and the kick chips are the last five, so N goes from 40 to 35 on the enclosure and its paisley skin. No other wear value changed |
| Coloured mode-legend dashes matching their LED states, with sufficient contrast, text labels kept | Done. Each dash is printed in its LED state colour over a 0.12 mm black outline: the option rendered for review since v02, made permanent. Labels unchanged. Contrast meets 3:1 at 2x; at 1x it is below 3:1 for Digital, Vintage and Clean Tape, accepted for P2 by the owner with verification in the JUCE integration (below) |
| Keep the fine scratches and material wear intensity | Unchanged |
| Keep the spun-aluminium finish on all main knob inserts, MIX included | Unchanged |
| Keep the v03 palette, typography, lighting, paisley, geometry and component design; Doto for the preset display | Unchanged |
| JUCE integration target | A provisional default editor of 720 x 720 logical px, with proportional resizing and proper HiDPI (1440 x 1440 physical at 2x). Recorded for the next milestone; nothing is integrated yet |

### QA (v03 final)

Result: **PASS WITH NOTES**. The criteria were written before any measurement.

- **Only the two changes.**
  - Data diff from v03: four new dash materials and four new outline objects; changed only the four dash slots, the chip
    attribute on two objects and the version properties. Base materials, node groups, other geometry and the scene
    (world, lights, cameras, colour management) are identical.
  - Render diff: 10 of the 30 matched views are identical to the approved renders to the pixel. In the other 20, every
    changed pixel is at a kick-chip site or a legend dash, apart from 4 px of indirect-light noise in one close-up.
- **Wear.**
  - The kick-chip sites now show clean paint; every other mark is as approved.
  - At plug-in size, the painted pixels that differ from v02 fall from 0.54 % to 0.34 %, measured outside the buttons,
    hardware and legend. The wear at 1x reads as edge flecks and a worked footswitch, as the owner chose.
- **Dash contrast.** Measured on the new target sizes against the 3:1 non-text minimum (WCAG 2.x, 1.4.11), taking the
  darkest dash pixel against the panel around it.
  - At 1440 px (720 logical at 2x): 4.75 to 8.43:1. Pass.
  - At 720 px (1x), the default editor on a 1x display (common on the Windows and Linux targets): Dirty Tape
    7.07:1, but Digital, Vintage and Clean Tape only 2.13 to 2.74:1, because the outline is 0.6 px. The colour still
    reads and the text labels carry the identification. Accepted for P2 by the owner (below).
- **Dash colour.** Each dash's hue is within 6.4 degrees of its LED state at both sizes; Digital reads as cool white.
- **Regression.**
  - Automated checks: 39 of 39 pass.
  - Trial GLB: every rig node and its extras are kept, with 266 nodes (262 plus the four outlines).
  - Display visibility is identical to v02.
- **Renders:** 33 views: the 30 matched views and three at the new editor size (720 px front and hero, 1440 px front).
  Every changed view was opened.
- **Remaining:**
  - [Medium, accepted for P2] the 1x dash contrast above; its verification moves to the JUCE integration.
  - [Low] each dash sits 1 um above its outline: bake the legend into the panel texture for the runtime, or it will
    z-fight in WebGL.
  - [Info] carried from v03: subtle jack nut marks; bright inserts in the ortho, catalog and rear views (the spun
    finish is kept by decision); the runtime bake of the paisley and wear.

### Dash contrast at 1x: decided (2026-12-14)

The owner closed the open item recorded in 126a878:

> "Accept the current dash outline for P2. During JUCE integration, verify contrast at all four window sizes and both
> standard and HiDPI resolutions. If necessary, minimally widen the outline to achieve 3:1 without altering the
> approved aesthetic."

The final master keeps the 0.12 mm outline; no Blender or render change was made. The four window sizes are not yet
defined in this repository: only the 720 x 720 logical default is recorded. The JUCE editor defines them, and the
verification follows.

### Next milestone

Integrate the approved production design into the JUCE plug-in, after merge authorization:
- bake the paisley and wear to textures;
- export the runtime GLB with the rig extras;
- build the WebView editor at the 720 x 720 logical target, with runtime acceptance;
- verify the legend-dash contrast (at least 3:1 against the panel, as measured for the final) at all four window sizes,
  at standard and HiDPI resolution. If a size falls short, widen the outline minimally until it reaches 3:1, without
  altering the approved aesthetic, and record the width and the measurements.

Publication of the private Blender assets and the outbound licence remain open.
