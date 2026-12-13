# P1 guitar audition checklist (candidate 0.2.0-p1)

**Completed 2026-12-13.** The owner's results are in
[P1-verification.md](evidence/P1-verification.md#owner-audition-of-p1-subjective), with
the final acceptance below it. This checklist is kept as it was used.

For the owner, with a guitar, in Logic Pro: the same set-up as the P0 audition (48 kHz,
buffer 64) unless a step says otherwise. What the tests measured is in
[evidence/P1-verification.md](evidence/P1-verification.md); this checklist covers what
only listening and a real host can establish. Write a verdict in each Result cell
(pass, fail or a note); leave untried items empty rather than inferring them.

## Install, and put P0 back afterwards

The candidate's AU has the same identity as the P0 AU, so installing it replaces P0 in
Logic. The P0 AU stays preserved in `auditions/p0-approved-20261213/`. From the
repository folder, with Logic closed:

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

It prints `e0b82f8829c4…` (P0). Then move P0 aside and install the candidate:

```bash
mkdir -p ~/FRACTURE-P0-aside && mv ~/Library/Audio/Plug-Ins/Components/FRACTURE.component ~/FRACTURE-P0-aside/
```

```bash
ditto auditions/p1-candidate-20261213/AU/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/FRACTURE.component
```

```bash
python3 scripts/tree-manifest.py ~/Library/Audio/Plug-Ins/Components/FRACTURE.component > /dev/null
```

It prints `7798643588e6…` (P1). Open Logic; it should rescan the AU (version 0.2.0). If it
still shows 0.1.0, rescan it in Logic's Plug-in Manager. The editor's status line reads
"P1 engineering build".

To put P0 back, with Logic closed (the P1 copy is preserved in `auditions/`):

```bash
mv ~/Library/Audio/Plug-Ins/Components/FRACTURE.component ~/.Trash/FRACTURE-P1.component
```

```bash
mv ~/FRACTURE-P0-aside/FRACTURE.component ~/Library/Audio/Plug-Ins/Components/
```

Then check it prints `e0b82f8829c4…` again, as above.

## Before listening

1. Open a session saved with P0 that uses FRACTURE. It should load with the same settings
   and AUTO GAIN off.

## Checks

Controls named as in the editor. "Defaults" means a fresh instance: Digital, Density
90 %, Time 20 %, Size 55 %, Shape 40 %, Pitch 0 st, Feedback 30 %, randomizers off, Mix
60 %, Reverb 30 %.

| # | Check | Settings | Listen for | Result |
|---|---|---|---|---|
| 1 | Digital against P0 | Defaults; play as in the P0 audition | The same sound as approved in P0. Nothing in Digital's sound is meant to have changed | |
| 2 | Clean arpeggios | Defaults, then Density 50 % and 100 % | Grain texture, clicks or zipper noise | |
| 3 | Reverse grains | Size 5–20 % | Backwards grains, smooth envelopes | |
| 4 | Octave textures | Pitch +12 st and −12 st (detents) | Pitch accuracy, artefacts on the transposed grains | |
| 5 | Freeze and sustained chords | Play for half a minute first, then a chord, FREEZE, play over it, release. Also try freezing within a few seconds of changing the medium | The held texture; no click on engage or release. Shortly after a medium change the buffer is mostly empty, so Freeze may hold little. For a sustained texture: Density 25 %, Size 75 %, Shape 70 %, Time Random +14 %, other randomizers off ([why](evidence/P1-freeze-investigation.md#5-a-smooth-sustained-frozen-texture)) | |
| 6 | High feedback and reverb | Feedback 90 % then 100 %, Reverb 100 % | Long build-up stays controlled (no runaway, no hard clipping); the tail after you stop | |
| 7 | Randomization extremes | Each of the four RND knobs fully left, then fully right (they are bipolar; centre is off) | Glitchy, varied grains; nothing silent or stuck. Fully right, the texture may need up to about 30 s to fill in Dirty Tape | |
| 8 | Delay mode | Size 100 %; SEED / TAP tapped in time | Delay repeats, tap tempo following your taps | |
| 9 | Gated and continuous grains | From continuous, press SEED / TAP a few times; then hold it for 4 s | Grains only while pressed; the 4 s hold returns to continuous | |
| 10 | Vintage Digital | Defaults, then items 2–7 briefly | Darker, band-limited (32 kHz) character. First audition of this medium | |
| 11 | Clean Tape | As 10 | Tape character. Note: loud input (peaks above about −3 dBFS) is now softly limited, as on the hardware | |
| 12 | Dirty Tape, A/B | As 10; also play the A/B files below | Since P1 the input is soft-clipped as on the hardware: slightly quieter, a different grit, and a faint floor (−55 dBFS) that remains in silence. **Choose:** keep it, keep it with the offset removed, or keep P0's Dirty Tape | |
| 13 | AUTO GAIN | Turn it on; play quietly, then loudly; stop for 30 s, then pick hard | The level is evened out over a few seconds. After a silence it is raised (up to 40×): the first hard note can be very loud (measured +15.6 dBFS). Turn your monitors down first | |
| 14 | AUTO GAIN switching | Toggle it while playing | A 50 ms fade, no click | |
| 15 | Bypass | Toggle BYPASS at Mix 0 %, then at Mix 60 % | At Mix 0 % bypass is about 2.5 dB louder (upstream's 0.75 dry gain). With AUTO GAIN on, the difference is much larger | |
| 16 | Quality changes | Switch between the four media while playing; also while FREEZE is on | The buffer clears on a change (silence until it refills, as on the hardware); a change while frozen waits until Freeze is released; no clicks or dropouts | |
| 17 | Hot input in Digital | A preceding gain plug-in driving the input above 0 dBFS | Input above 0 dBFS is now hard-clipped (upstream); P0 passed it unclipped. **Choose:** keep, or pass Digital's input unclipped as in P0 | |
| 18 | CPU | Logic's CPU meter at buffer 64, then 32 | No dropouts | |

## Host checks (not covered by any automated test)

| # | Check | How | Result |
|---|---|---|---|
| H1 | Save and reopen | Change several controls, including AUTO GAIN and the medium; save, quit, reopen | |
| H2 | Silence suspension | Stop the transport with FREEZE off, wait, restart | Clean restart, no burst | |
| H3 | Offline bounce | Bounce a region twice | The two bounces should match (a second prepare now renders as the first) | |
| H4 | Tail | Bounce, including the audio tail, with the region ending while reverb or feedback is high | Logic should render up to 40 s after the region (the plug-in reports a 40 s tail); a held Freeze or delay mode at high feedback sounds longer and will be cut | |

## A/B files for Dirty Tape

`auditions/p1-candidate-20261213/ab-dirty-tape/`: `defaults_dirty_P0.wav` and
`defaults_dirty_P1.wav`, and the same for `busy` and `delay_freeze_seed`. They are 4 s
renders of a synthetic plucked tone (not a guitar), from the engine harness, not
level-matched: P1 is about 0.7 dB quieter.

## Verdict

| | |
|---|---|
| Date, host, rate, buffer | |
| Guitar | |
| Overall | |
| Decisions (12, 17) | |
