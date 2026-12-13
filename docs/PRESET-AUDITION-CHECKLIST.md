# Factory preset audition checklist (candidates 0.3.0-presets and 0.3.1-presets)

**Completed 2026-12-13: all ten presets approved.** The first round approved seven; the
second approved the three revised ones. Decisions are recorded in
[PRESETS.md](PRESETS.md#owner-decisions-third-round-2026-12-13).

## Second round: candidate 0.3.1-presets

Only Stutter, Shatter and Degraded Memory changed; the seven approved presets are
byte-identical. What changed and why is in [PRESETS.md](PRESETS.md) and
[DSP-BEHAVIOR.md, section 9](DSP-BEHAVIOR.md#9-wet-onset-and-rhythmic-repeats).

**Install.** Done on 2026-12-13 at the owner's request: tree `2b7b2ae81538…` installed, auval passed three times, reporting 0.3.1. The steps are kept for reference. From
the repository folder, with Logic closed, check that `99477c3429f4…` (0.3.0) is
installed, then replace it. 0.3.0 stays preserved in
`auditions/p1-presets-candidate-20261213/` and in the local archive:

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

```bash
rm -rf ~/Library/Audio/Plug-Ins/Components/FRACTURE.component && ditto auditions/p1-presets-r2-candidate-20261213/AU/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/FRACTURE.component
```

```bash
auval -v aufx Frct SwLb
```

Run auval until it reports 0.3.1 (0x301): the first runs after a swap can still report
the previous version. The tree digest is `2b7b2ae81538…`. To go back to 0.3.0, use the
same commands with `auditions/p1-presets-candidate-20261213/`.

| # | Preset | Listen for | Try | Result |
|---|---|---|---|---|
| 6 | Stutter | Two or three hard-edged repeats, about 125 and 160 ms; a chopped loop when frozen | Stabs and muted rhythm; FREEZE while playing, move TIME | Approved (owner, 2026-12-13) |
| 7 | Shatter | Glitchy fragments of the last few seconds within a fraction of a second, distinct from Fracture | Single notes and short phrases with gaps; FREEZE | Approved (owner, 2026-12-13) |
| 10 | Degraded Memory | The approved worn, saturated sound, now following the playing within about half a second | Slow phrases and chords; FREEZE | Approved (owner, 2026-12-13) |

## First round: candidate 0.3.0-presets


For the owner, with a guitar, in Logic Pro: 48 kHz, buffer 64, as for the P0 and P1
auditions. What each preset is meant to do, its exact values and its measurements are in
[PRESETS.md](PRESETS.md). This checklist covers what only listening can decide. Write a
verdict in each Result cell (keep, retune, replace, or a note). Leave untried items
empty.

## Install, and put P1 back afterwards

**Done on 2026-12-13.** The candidate is installed (tree `99477c3429f4…`, auval passed
twice, reporting 0.3.0) and P1 is in `~/FRACTURE-P1-aside/` (tree `7798643588e6…`). The
install steps below are kept for reference. To go back to P1, use the two commands at
the end of this section.

The candidate's AU has the same identity as P1's, so installing it replaces P1 in Logic.
P1 stays preserved in `auditions/p1-candidate-20261213/`, and P0 in
`auditions/p0-approved-20261213/` (and in `~/FRACTURE-P0-aside/`, untouched). From the
repository folder, with Logic closed, first check what is installed:

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

It prints `7798643588e6…` (P1). Move P1 aside and install the candidate:

```bash
mkdir ~/FRACTURE-P1-aside && mv ~/Library/Audio/Plug-Ins/Components/FRACTURE.component ~/FRACTURE-P1-aside/
```

```bash
ditto auditions/p1-presets-candidate-20261213/AU/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/FRACTURE.component
```

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

It prints `99477c3429f4…` (the candidate). Open Logic. The plug-in should show a PRESET
row under the title: that is the sign the candidate is loaded. If Logic still shows
0.2.0, rescan the AU in Logic's Plug-in Manager. `auval` can go on reporting the old
version for a while after a swap (the system's component cache), so the digest is the
check of what is installed.

To put P1 back, with Logic closed (the candidate stays preserved in `auditions/`):

```bash
mv ~/Library/Audio/Plug-Ins/Components/FRACTURE.component ~/.Trash/FRACTURE-0.3.0-presets-$(date +%Y%m%d-%H%M%S).component
```

```bash
mv ~/FRACTURE-P1-aside/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/ && rmdir ~/FRACTURE-P1-aside
```

Then the digest command above prints `7798643588e6…` again. These steps were rehearsed
on 2026-12-13: install, then rollback, gave back P1 byte for byte (same tree digest),
removed the aside folder, and left the candidate's copy intact in the Trash.

## The selector

| # | Check | Result |
|---|---|---|
| S1 | A new instance shows "Fracture" and sounds like the approved P0 default | |
| S2 | `<` and `>` step through all ten presets and wrap around; the list recalls any preset | |
| S3 | Turning a knob marks the list "(edited)"; recalling the preset again clears it | |
| S4 | With FREEZE, AUTO GAIN or BYPASS on, a recall turns them off (recall un-bypasses: is that what you want?) | |
| S5 | Save the Logic project on, say, Shatter; close and reopen it: the list shows Shatter and it sounds the same | |
| S6 | Switching presets while playing: no click, burst or level jump you would call a fault | |
| S7 | Levels across the bank feel even enough. Measured: within −1.7 to +3.3 dB of Fracture | |

## Preset by preset

Play each preset as suggested, then as you like. "Seed" means the SEED / TAP button.

| # | Preset | Listen for | Try | Result |
|---|---|---|---|---|
| 1 | Fracture | The approved P0 texture, unchanged | Anything | |
| 2 | Tape Echo | Warm repeats near 320 and 410 ms, gently moving | Single notes with gaps | |
| 3 | Afterglow | Dry guitar into a large reverb, no grains | Chords, slow lines | |
| 4 | Celestial | Octave-up shimmer building over a few seconds | Held notes, open chords; FREEZE for a pad | |
| 5 | Displacement | An octave down, with some grain texture | Single notes, riffs | |
| 6 | Stutter | Gated rhythmic repeats every 200 ms | Stabs; FREEZE to loop a slice; move TIME while frozen | |
| 7 | Shatter | Random slices of the last seconds, Dirty Tape saturation | Phrases, then stop and listen; FREEZE to scatter a fixed pool | |
| 8 | Resonance | A metallic comb at C2 (65 Hz), each note swelling backwards and ringing about half a second | Short and muted notes; nudge DENSITY right to lower it | |
| 9 | Suspension | A smooth, steady frozen chord | See below | |
| 10 | Degraded Memory | Worn, wavering, saturated grains; Dirty Tape's character | Slow phrases and chords; FREEZE | |

## Suspension in all four media

Freeze is off on recall. For each Quality:

1. Recall Suspension, then set Quality.
2. Strum a chord and let it ring at least 4 seconds.
3. Press FREEZE while it rings, and listen for 20 seconds. Then play over it.
4. Press FREEZE again to release.

| Quality | Smooth, steady, the chord still recognisable? | Level against Digital | Result |
|---|---|---|---|
| Digital | | (reference) | |
| Vintage Digital | | | |
| Clean Tape | | | |
| Dirty Tape | | | |

Outstanding observation, not corrected: at the plug-in's default settings, the frozen
wet sound of the tape media measured 6–7 dB quieter than the wet sound before Freeze.
It was not measured at Suspension's settings. Say whether you hear a level drop that
matters.

## Seed taps (optional, not part of any preset)

SEED / TAP in a delay preset hands the delay to tapped tempo, and the preset list then
shows "(edited)". In the measurement, four presses set the delay reliably; two or three
often did not. At Tape Echo's and Stutter's Density the delay becomes a fraction of
the tapped interval (⅛ to 1/10), so repeats get short. Recalling the preset gives the
knobs back. If you try it, note what you hear here: ______

## Decisions for the owner

| # | Decision | Answer |
|---|---|---|
| D1 | Keep, retune or replace each preset (the table above) | |
| D2 | Expose the presets to hosts as programs (adds a VST3 "Program" parameter; the order becomes permanent), or keep the editor-only list | Deferred until the final preset-management development (owner, 2026-12-13) |
| D3 | Keep Fracture as the default | Yes (owner, 2026-12-13) |
| D4 | Resonance, with its corrected description | Kept (owner, 2026-12-13) |
