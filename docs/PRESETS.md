# FRACTURE factory presets

**All ten approved by the owner's audition, 2026-12-13.** Seven were approved as built in
0.3.0-presets. Stutter, Shatter and Degraded Memory were approved after their revision in
0.3.1-presets, the approved bank and the musical reference for later development
([candidate](#candidate-031-presets)). Fracture is the default. The host program list is
deferred to final preset management.

The sound is the owner's call. The numbers below only show that each preset is free of
the faults a test can find. They were measured with guitar-like test signals, not a
guitar.

## Credits and sources

- **Video.** The bank is inspired in part by Fess Grandiose's Beads demonstration,
  *5 Ways to Use Beads From Mutable Instruments* (Reverb, 27 April 2021,
  <https://www.youtube.com/watch?v=eV4C3PQ4PK0>). Its chapters (delay, reverb, shimmer
  reverb, pitch shifter, beat repeater, beat splicer, oscillator) suggested what the bank
  should cover. Its description gives no settings and its captions were not available,
  so **no value here comes from the video**, and no preset claims to reproduce a patch
  from it.
- **Manual.** The official Beads manual
  (<https://pichenettes.github.io/mutable-instruments-documentation/modules/beads/manual/>)
  describes what each control does. The relevant points are Density's two sides, delay
  mode with Size fully clockwise, Freeze looping a slice in delay mode, and Shape gating
  delay repeats.
- **Code.** The upstream source (`third_party/eurorack/beads`, commit `f4cfa76`) gives
  the exact laws: grain rates, delay times, the mix law and the feedback law.
- **Measurement.** Every value was chosen or checked by the qualification test below.

Many of the video's and the manual's techniques use control voltages, an external clock
or patched feedback: a fast arpeggio into Pitch for chords, an envelope scrubbing Time,
a sequencer playing slices, an audio-rate clock into Seed. FRACTURE has no CV inputs.
These presets are panel-only translations of those ideas, not reproductions.

## How a recall works

- A preset sets all twelve knobs, Quality and Seed Mode. It also releases Freeze and
  Seed and turns AUTO GAIN and Bypass off. **Recalling a preset un-bypasses the plug-in.**
- Freeze is always off after a recall. The buffer is not part of a preset: play into it,
  then engage Freeze.
- Each value is set as a host gesture (begin, set, end), so a host that records
  automation records the recall. A host playing automation for a parameter overrides the
  recalled value, as for any knob.
- Nothing about presets is saved in the plug-in's state: no index, no name. The state
  holds parameter values only, in the same format as P1 (state version 1). The editor
  works out which preset the values match, 30 times a second. A session saved with a
  preset restores those values, and the list shows that preset again.
- A recall sets Seed Mode back to Continuous, which takes the delay away from a tapped
  tempo and back to Density (measured: after taps then a recall, Tape Echo and Stutter
  repeat exactly as untapped). See [Seed taps](#seed-taps-outstanding-observation).
- The editor's list shows the matching preset. After a knob moves it shows the last
  preset recalled, marked "(edited)". Values that match no preset and follow no recall
  show "Custom settings". `<` and `>` step through the bank and wrap around.

**Where the presets live.** The table is `src/engine/factory_presets.h`: plain data with
no JUCE, used by the plug-in, its tests and any future editor (the Blender-based UI can
use it unchanged). The ids (`fracture`, `tape-echo` and so on) are stable: never rename
or reuse one. The test suite pins the ids, names and order.

**Not done: a host program list.** The plug-in still reports a single program to hosts.
Exposing the ten presets as host programs would add a VST3 "Program" parameter and fix
the bank's order permanently. That is an owner decision, deferred until the bank is
approved (see [Deferred decisions](#deferred-decisions)).

## The bank

As the editor shows them. The raw positions in [0, 1] are in
`src/engine/factory_presets.h`. "Rnd" is the knob's random amount: "off" means none.

| Preset | id | Quality | Density | Time | Size | Shape | Pitch | Time Rnd | Size Rnd | Shape Rnd | Pitch Rnd | Feedback | Mix | Reverb |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Fracture | `fracture` | Digital | 90 % | 20 % | 55 % | 40 % | 0 st | off | off | off | off | 30 % | 60 % | 30 % |
| Tape Echo | `tape-echo` | Clean Tape | 82 % | 0 % | delay | 0 % | 0 st | +5 % | off | off | off | 35 % | 12 % | 20 % |
| Afterglow | `afterglow` | Digital | 50 % | 20 % | 55 % | 40 % | 0 st | off | off | off | off | 0 % | 0 % | 85 % |
| Celestial | `celestial` | Digital | 82 % | 25 % | 70 % | 70 % | +12 st | off | off | off | off | 45 % | 50 % | 70 % |
| Displacement | `displacement` | Digital | 25 % | 5 % | 70 % | 65 % | −12 st | +8 % | off | off | off | 0 % | 70 % | 15 % |
| Stutter | `stutter` | Vintage Digital | 87 % | 0 % | delay | 20 % | 0 st | off | off | off | off | 25 % | 25 % | 10 % |
| Shatter | `shatter` | Dirty Tape | 90 % | 0 % | 38 % | 25 % | 0 st | +14 % | +23 % | off | off | 20 % | 55 % | 20 % |
| Resonance | `resonance` | Digital | 0 % | 0 % | 5 % | 50 % | 0 st | off | off | off | off | 0 % | 50 % | 10 % |
| Suspension | `suspension` | Digital | 25 % | 20 % | 75 % | 70 % | 0 st | +14 % | off | off | off | 0 % | 70 % | 40 % |
| Degraded Memory | `degraded-memory` | Dirty Tape | 75 % | 0 % | 70 % | 55 % | 0 st | +8 % | +3 % | off | +2 % | 25 % | 60 % | 30 % |

Seed Mode is Continuous in every preset.

**Two facts behind the values:**

- **Density.** In granular mode, Density left of centre gives regular grains: 131 per
  second fully left, halving for every 6.25 % turned toward the centre, so 8 per
  second at 25 %. Right of centre it gives random grains, up to 65 per second on average fully
  right (22 at 90 %). The centre makes none.
- **Delay mode** (Size fully right). Density sets the delay: the further from centre,
  the shorter. Right of centre it adds a second tap at 0.77 of the delay. Time
  multiplies the delay.

## Preset by preset

Levels are from the qualification test. **Loudness** is the K-weighted loudness of
20 s of playing, given relative to Fracture's (−27.4 LUFS). A plain dry signal (Mix 0,
Reverb 0) measures +2.3 dB on this scale: Fracture is quieter than its own dry signal,
because its Mix of 60 % lowers the dry path and its grains are sparse.

### 1. Fracture

- **Character.** The approved P0 default: a granular texture behind the dry guitar.
  These are exactly the parameter defaults, unchanged since P0.
- **Playing.** Anything. Single notes leave room for the grains.
- **Freeze and Seed.** Optional. Freeze holds the last few seconds as a cloud.
- **Limitations.** None new.
- **Verified.** The table equals the parameter defaults and P0's values, and a new
  instance shows "Fracture". Loudness reference (−27.4 LUFS), peak −11.2 dBFS.

### 2. Tape Echo

- **Character.** A warm two-tap echo: repeats near 320 and 410 ms, the second at 0.77
  of the first, with a slowly modulated gain. A little Time Random moves the delay time.
  Clean Tape's 12-bit buffer and soft-limited feedback soften each repeat.
- **Playing.** Single notes and short phrases with gaps.
- **Freeze and Seed.** Freeze loops one delay's worth of audio. Tapping Seed hands the
  delay to the tap clock, and Density then picks a fraction of the tapped interval: ⅛
  to 1/10 at this Density, so four presses 500 ms apart gave 50 ms repeats. Not part of
  this preset ([Seed taps](#seed-taps-outstanding-observation)).
- **Limitations.** Clean Tape has no wow and flutter; only Dirty Tape does. The
  modulation is Time Random and the second tap's gain. The repeats sit 5.4 dB under the
  dry note: louder repeats would make this preset more than 4 dB louder than Fracture.
  Feedback can go up (no runaway up to 60 % in the measurement), at the cost of
  loudness.
- **Verified.** +3.2 dB, peak −8.4 dBFS, tail −82 dBFS 38–40 s after playing stops.

### 3. Afterglow

- **Character.** Reverb only. At Density's centre no grains play, so the guitar goes
  dry into a large reverb (85 %).
- **Playing.** Chords and slow lines.
- **Freeze and Seed.** None: with no grains, Freeze has nothing audible to hold.
- **Limitations.** The reverb is upstream's, unchanged, with no pre-delay or decay
  control. Turning Density away from the centre brings grains in.
- **Verified.** +3.3 dB, peak −11.6 dBFS, silent 38–40 s after playing stops.

### 4. Celestial

- **Character.** Shimmer: grains an octave up, fed back (45 %) and into the reverb, so
  octaves build above the guitar.
- **Playing.** Held notes and open chords; the octave stack takes a few seconds to
  build.
- **Freeze and Seed.** Freeze holds the shimmer as a pad.
- **Limitations.** Granular shimmer, not the pitch-shifted reverb feedback of a
  dedicated shimmer pedal. Grains are random (about 9 a second), so the octave
  flickers. More Feedback adds further octaves.
- **Verified.** With a 220 Hz tone in, 440 Hz comes out 3.7 dB under 220 Hz (pass:
  above −12 dB). +3.2 dB, peak −10.6 dBFS.

### 5. Displacement

- **Character.** An octave down: long, overlapping regular grains (8 a second) at
  −12 semitones, read from slightly varying places.
- **Playing.** Single notes and riffs. Fast passages smear.
- **Freeze and Seed.** Freeze holds an octave-down drone.
- **Limitations.** Granular pitch shifting, not a tracking octave pedal: there is
  grain texture and a short lag.
- **Verified.** With a 220 Hz tone in, 110 Hz comes out 2.4 dB above 220 Hz. +0.7 dB,
  peak −11.5 dBFS.

### 6. Stutter

Revised in 0.3.1 after the owner's audition, which heard a slapback.

- **Character.** Chopped rhythmic repeats from two taps, about 125 and 160 ms apart
  (Density 87 %, right of centre, mono input), in Vintage Digital's 12-bit colour.
  Shape 20 % gates each repeat with an instant attack and a decay through the period, so
  repeats start hard instead of swelling. 0.3.0's Shape 65 % put the gate's peak
  mid-period and Feedback gave one audible echo: the slapback.
- **Playing.** Short stabs and muted rhythm.
- **Freeze and Seed.** This is the beat-repeat preset: engage Freeze to loop the
  current slice, chopped the same way. Time picks the slice. Release Freeze to play on.
  Tapping Seed hands the delay to the tap clock
  ([Seed taps](#seed-taps-outstanding-observation)).
- **Limitations.** Feedback gives two clear repeats, not a long train: no setting tried
  gives more before the feedback step. The sustained stutter is Freeze's. Left of
  centre (Density 13 %) the frozen loop is chopped deeper (35 dB against 19 dB), but
  those settings peaked above 0 dBFS just after the first note on a fresh instance, so
  they fail the no-clip criterion
  ([DSP-BEHAVIOR.md, section 9](DSP-BEHAVIOR.md#9-wet-onset-and-rhythmic-repeats)). The
  comment in `factory_presets.h` says about 150 ms; the measured taps are 125 and
  160 ms. No host tempo sync.
- **Verified.** First repeat 1.9 dB under the dry note. +3.8 dB, peak −2.8 dBFS. Frozen,
  each period's loudest and quietest parts are 19 dB apart (measured at Mix 30 %).

### 7. Shatter

Revised in 0.3.1: the owner heard the grains arrive too late and too close to Fracture.

- **Character.** Glitchy fragments of what was just played: about 22 random grains a
  second (Density 90 %), 10–37 ms long, some reversed (Size 38 %, near its shortest
  point, with Size Random +23 %), with hard edges (Shape 25 %, as before), read from
  the last 0–4.5 s (Time 0,
  Time Random +14 %), in Dirty Tape's saturated buffer.
- **Onset.** First wet output 0.22 s after the first note, fully developed by 2.5 s.
  0.3.0 read 7–22 s back in Dirty Tape's 32 s buffer (Time 40 %, Time Random +48 %): its
  first grain came 7.8 s after the first note
  ([DSP-BEHAVIOR.md, section 9](DSP-BEHAVIOR.md#9-wet-onset-and-rhythmic-repeats)).
- **Not established.** Whether it sounds more fragmented and further from Fracture. The
  grains are shorter (10–37 ms against about 20–60), about three times as frequent and
  partly reversed, but the measured spread did not rise (15.6 to 15.2 dB). Shape is
  unchanged. For the audition to decide.
- **Playing.** Phrases and single notes. The fragments follow the playing.
- **Freeze and Seed.** Freeze turns the last seconds into a fixed pool of fragments.
- **Limitations.** Panel randomness only: no clocked slicing. With silence in, Dirty
  Tape's grains replay a DC offset as a faint noise near −61 dBFS (the open Dirty Tape
  decision in the P1 record).
- **Verified.** −0.1 dB, peak −8.8 dBFS. Tail −61.5 and idle −61.1 dBFS, the medium's
  floor.

### 8. Resonance

- **Character.** A metallic comb at C2 (65.4 Hz) and its harmonics, on a backwards
  smear. Regular grains start 130.8 times a second (Density fully left). At Size 5 %
  they are long, about 0.7 s, and reversed, so the output at any moment sums the
  newest audio at points 15.3 ms apart: twice the grain spacing, a comb an octave
  under the grain rate. Each note swells backwards and rings about half a second (the
  grain's length).
- **Playing.** Short notes and percussive muted strings. The comb is at C2 whatever you
  play.
- **Freeze and Seed.** Freeze holds the ringing buzz.
- **Tuning.** Nudge Density right to lower the comb: one semitone per 0.52 % on the
  knob, so 5 % is about 38 Hz.
- **Limitations.** The pitch is fixed by Density, not by the guitar. A first version
  used delay mode at its shortest delay (20 ms, a comb with notches every 50 Hz), but
  it rang only 50 ms. In that setting Feedback changed nothing up to 22 %, and from about
  25 % the loop oscillated, held only by the limiter, which ducked the dry guitar by up
  to 19 dB. The regular-grain route rings nine times longer at the same loudness.
- **Verified.** A 20 ms burst rings 460 ms. White noise in: the output's autocorrelation
  is 0.41 at 15.29 ms (65.4 Hz), the comb. +2.9 dB, peak −9.0 dBFS.
- **Correction.** Until the review of 2026-12-13 this section described very short
  grains ringing at C3, and cited a "comb 10.8 dB deep". Both were wrong. Grains are
  short only near Size 33 %; at 5 % they are long and reversed. The 10.8 dB was the
  spread between the highest and lowest point of a noise spectrum (200–700 Hz), which
  white noise produces with no comb at all. The comb was then measured by
  autocorrelation, and found at C2, not C3
  ([evidence/presets-P1-review.txt](evidence/presets-P1-review.txt)). The values did not
  change, and the owner kept the preset as corrected (2026-12-13).

### 9. Suspension

- **Character.** A smooth, sustained frozen texture, from the Freeze investigation
  ([evidence/P1-freeze-investigation.md](evidence/P1-freeze-investigation.md)): Density
  25 %, Size 75 %, Shape 70 %, Pitch 0 st, Time Random +14 %, as established there and
  unchanged. Mix 70 %, Reverb 40 %, Feedback 0, Digital.
- **Playing, and capturing.** Freeze is off on recall. To capture:
  1. Recall Suspension.
  2. Play a chord or a phrase and let it ring for at least 4 seconds. The grains read
     the last few seconds, and the frozen sound is what the buffer holds when you press
     Freeze.
  3. Press FREEZE while the sound is still ringing. The editor's status line shows
     FROZEN.
  4. Play over the drone, or change Time to move through the held audio.
  5. Press FREEZE again to release; recording resumes at once.
- **Limitations.** Freeze is upstream's. The sound holds the buffer's grains, not a
  spectral freeze. Its smoothness depends on what was in the buffer.
- **Outstanding observation, not corrected.** In the Freeze investigation, at the
  plug-in's default settings with the wet signal alone, the frozen sound of the tape
  media was 6–7 dB quieter than before Freeze (Clean Tape −35.3 against −29.0 dBFS,
  Dirty Tape −37.0 against −29.8). It was not measured at Suspension's settings: the
  table below compares a different pair, the whole output while the chord plays (dry
  and wet) with the frozen output with silence in. The cause is not established.
  Nothing was changed for it.
- **Verified in all four media.** A 40 s strummed A-major chord (A2 E3 A3 C♯4), then
  Freeze from 40 to 60 s with silence in. Measured over 45–60 s. The pass criteria,
  written before the run, are fluctuation ≤ 4 dB, level ≥ −40 dBFS and the four notes
  within 6 dB of each other.

  "Before" is the whole output over the 10 s before Freeze, the chord still sounding
  (dry and wet); "frozen" is the output with silence in. Not the wet-only comparison
  of the observation above.

  | Quality | Fluctuation | Frozen level (before) | Notes A2 E3 A3 C♯4 |
  |---|---|---|---|
  | Digital | 2.9 dB | −22.2 dBFS (−22.6) | −26 −26 −25 −25 |
  | Vintage Digital | 3.1 dB | −25.9 dBFS (−23.9) | −28 −29 −31 −29 |
  | Clean Tape | 3.3 dB | −23.4 dBFS (−22.3) | −27 −27 −26 −27 |
  | Dirty Tape | 3.1 dB | −24.3 dBFS (−23.0) | −27 −30 −27 −28 |

  +2.3 dB, peak −9.5 dBFS (Digital, playing).

### 10. Degraded Memory

Revised in 0.3.1, Time only: the owner liked the sound and heard the wet arrive late.

- **Character.** A saturated, worn granular memory: Dirty Tape's saturation, wow and
  flutter, with long random grains (about four a second) and a little feedback. Dirty
  Tape's added saturation is the character the owner asked to preserve; every setting
  but Time is unchanged.
- **Onset.** Time 0 reads the last 0–2.5 s (Time Random +8 %): first wet output 0.52 s
  after the first note, developed by 2.0 s. 0.3.0's Time 45 % read 13–16 s back: 13.5 s
  of dry signal before the first grain.
- **Playing.** Slow phrases and chords.
- **Freeze and Seed.** Freeze holds a wavering, degraded loop.
- **Limitations.** Size Random (+3 %) and Pitch Random (+2 %) sit just outside the
  knobs' dead zone, so they do very little. They are there as starting points to turn
  up. The idle floor is Dirty Tape's, as for Shatter. Grains now read recent audio, not
  audio from 13–16 s before: the sense of distant memory is the owner's to judge.
- **Verified.** +0.2 dB, peak −8.3 dBFS. Tail −59.9 and idle −59.8 dBFS, within 3 dB of
  the medium's floor.

## Seed taps (outstanding observation)

Tap tempo is engine behaviour, not part of any preset, and was not qualified. The
editor's first press on SEED / TAP switches Seed Mode to Gated, which hands the delay to
the tap clock; that press is not itself a tap. Density then picks a fraction or
multiple of the tapped interval (upstream's ratio table), and Time multiplies it. A
recall, or SEED: CONTINUOUS, gives the delay back to Density.

Measured with Stutter's medium at Density 50 % and Time 0, where the delay should equal
the interval between presses (a burst 2.5–3.5 s after the last press):

| Presses | 250 ms apart | 500 ms apart | 1000 ms apart |
|---|---|---|---|
| 2 | 245 ms | none (no repeat beyond the burst) | 495 ms |
| 3 | none | 495 ms | 1000 ms |
| 4 | 250 ms | 500 ms | 995 ms |

Four presses were right in every case measured; two or three were not. The cause is not
established: it may be upstream's tap clock, which would behave the same on the
module, or this plug-in's handling of Seed. Nothing was changed. While tapping, the
delay presets stayed safe (finite, peaks −8.7 and −7.7 dBFS, no silence).

Owner's decision (2026-12-13): not investigated yet; a later timeboxed investigation,
30 minutes at first. Its starting point is the press-count table in `engine_tests`
("Stutter at Density 50 %").

## Qualification

`fracture_tests` renders every preset through the engine. CI runs it on macOS, Windows
and Linux; the output recorded here is the macOS run, in
[evidence/presets-P1.txt](evidence/presets-P1.txt) and, for the checks added after the
review, [evidence/presets-P1-review.txt](evidence/presets-P1-review.txt). The stimulus is a
guitar-like phrase, peaking at −6 dBFS: plucked strings (Karplus-Strong), 8 s of single
notes, 8 s of strummed three-note chords, a note held 4 s, then 40 s of silence. 48 kHz,
256-frame blocks, AUTO GAIN, Freeze and Bypass off.

| Criterion | Pass |
|---|---|
| Level | K-weighted loudness of the playing within ±4 dB of Fracture's |
| Peak | No sample above 0 dBFS |
| No silence | Every 1 s window while playing: output no more than 20 dB under the input |
| Tail | Level 38–40 s after playing stops at most −70 dBFS, or the medium's floor + 3 dB, and not rising |
| Idle | Silence in, level over 30–40 s at most −70 dBFS, or the medium's floor + 3 dB |
| Finite | No NaN or infinity |
| Octaves | Celestial and Displacement: the octave within 12 dB of the 220 Hz input tone |
| Suspension | As above, in all four media |
| Switching | All ten recalled in turn every 2 s while playing, one engine: finite, no sample above 0 dBFS |
| Resonance (a guard, not a target) | A 20 ms burst rings at least 200 ms; white noise in, the output's autocorrelation at twice the grain spacing is at least 0.25 (set after measuring 0.41) |
| Seed taps | Delay presets, four presses 500 ms apart while playing: finite, no sample above 0 dBFS, no silence. After taps then a recall, the first repeat within 10 ms of the untapped preset's |

Also asserted: the ids are unique and the values in range; no two presets are equal;
Fracture equals the P0 defaults; the octave knob positions give exactly ±12 semitones.

`fracture_plugin_tests` recalls each preset in the plug-in. It starts from the next
preset, frozen, with AUTO GAIN and Bypass on, then checks that:

- the values are exact;
- Freeze, Seed, AUTO GAIN and Bypass are off;
- the new Quality is applied;
- each of the 18 parameters had one balanced gesture;
- the audio is finite;
- a new instance restores the preset from the saved state.

It also checks that a new instance is Fracture and that an edited preset matches
nothing.

**Results.** Every criterion passes for every preset. Margins: the loudest preset is
Afterglow at +3.3 dB. The loudest peak is Stutter's, −7.8 dBFS. Switching peaks at
−8.6 dBFS.

**Results, 0.3.1** ([presets-r2.txt](evidence/presets-r2.txt)). Every criterion passes
for every preset, unchanged criteria. The seven approved presets give the same results
line for line. Margins: the loudest preset is now Stutter, +3.8 dB against the ±4 dB
window, and the loudest peak is Stutter's, −2.8 dBFS. Switching peaks at −7.0 dBFS.
A wet-onset measurement on intermittent plucks was added, with guards on Shatter and
Degraded Memory: first audible within 1.0 s, developed within 4.0 s
([DSP-BEHAVIOR.md, section 9](DSP-BEHAVIOR.md#9-wet-onset-and-rhythmic-repeats)).

### Criteria changed after the first run

The criteria were written before any tuning run. After the first run, two were changed,
because they failed the reference itself rather than a preset:

1. **No silence.** Was: every 1 s window while playing above −50 dBFS. Fracture, the
   approved P0 sound, measured −51.8 dBFS in its quietest window: the phrase itself has
   quiet moments. The criterion became relative to the input (output no more than
   20 dB under it). In that run, Afterglow (−56.1), Displacement (−56.7) and Resonance's
   first version (−57.0) also failed the absolute floor.
2. **Tail and idle.** Was: −70 dBFS for every medium. Dirty Tape with Fracture's own
   settings measures −62.0 dBFS (tail) and −61.7 dBFS (idle). Its grains replay the DC
   offset left by its input stage, an open P1 decision. The limit became −70 dBFS or the
   medium's own floor + 3 dB.

The first run's output is kept in [evidence/presets-P1.txt](evidence/presets-P1.txt).
The level window (±4 dB) was **not** changed. The delay presets were brought inside it
by lowering their Mix instead.

### Limits of the engine found while tuning

- **Fracture is quiet.** It sits 2.3 dB under its own dry signal. A preset with a plain
  dry path and anything added is already near +3 dB. Delay presets can have only
  moderate repeats inside the ±4 dB window.
- **Feedback runs away at short delays.** In delay mode the loop switches from stable
  to self-oscillating over a narrow step of Feedback: 20–25 % in Digital at Density 3 %
  (a 22 ms delay), 30–40 % at 0.3.0 Stutter's setting (Density 15 %) in Vintage Digital. Above the step, the
  limiter holds the level and ducks the dry guitar. The cause is not established: the
  feedback law alone gives a loop gain far under one at 25 % (0.25² × 1.5 ≈ 0.09 in
  Digital). No DSP was changed for it; the presets keep well below it.
- **Shortest delay.** In delay mode the shortest delay is 20 ms in Digital, longer in
  the other media (40–70 ms). Delay mode cannot make high, bell-like resonances.

## Candidate 0.3.0-presets

| | |
|---|---|
| Record | [ops/releases/0.3.0-presets/manifest.json](../ops/releases/0.3.0-presets/manifest.json), class `audition` (manifest SHA-256 `64f5bb44d635c9b925260a4be284a112e94d2ea0df58dd9682652a5447498641`) |
| Source | `718d714`, clean tree. The manifest was written at `a67510d`, which adds evidence only |
| Build | 2026-12-13 20:31:31–20:32:05Z, `build/`, Release, arm64, macOS deployment target 11.0, Apple clang 21.0.0, ad-hoc linker signature. `ctest`: 5 of 5 suites pass, `p0_reference` included |
| Preserved at | `auditions/p1-presets-candidate-20261213/` (not in Git) |
| Local archive | `auditions/archive/fracture-auditions-20261213.tar.zst` (not in Git), SHA-256 `89872105e619cdfa0f2efa6b76ea0662c097cbacdc2da787341edc3ac308f58e`, holding all of `auditions/`: P0, P1 and this candidate. Its manifest, `fracture-auditions-20261213.manifest.json` beside it, gives the source revisions and checksums. Restored into an empty folder on 2026-12-13, all seven builds matched their committed tree listings and executable digests, and the whole tree matched the originals; a one-byte change made the check fail. **This is a verified local archive on the same disk, not an independent off-device backup.** The owner accepted the risk of same-disk storage for this milestone (2026-12-13). Nothing was uploaded anywhere. The original audition folders are kept |
| Installed | Yes, since 2026-12-13, for the owner's audition: tree `99477c3429f4…`, auval passed twice, reporting 0.3.0. P1 is kept beside it at `~/FRACTURE-P1-aside/FRACTURE.component` (tree `7798643588e6…`, verified) for the rollback in the [checklist](PRESET-AUDITION-CHECKLIST.md) |
| Since | Later commits change tests, documents and comments only: `git diff 718d714 -- src CMakeLists.txt` shows two comments in `src/engine/factory_presets.h`, rewritten in the same lines. The candidate was not rebuilt |

| Bundle | Executable SHA-256 | Whole-tree digest ([listings](../ops/releases/0.3.0-presets/)) |
|---|---|---|
| AU `FRACTURE.component`, version 0.3.0 | `318e69b96f10258affd15a2c95e94c609d409db722573c69491e2d1997f0f444` | `99477c3429f425e0790eafa4dae8a928cd78f71a518a89d549a393a45813748c` |
| VST3 `FRACTURE.vst3` | `d11e6d4a9d97b1c0b051b86bc1b4e31477123b6a2e25ba2aad70378031f6882a` | `cdba6c58e657a2b9db5f7df8a96b7be6ab82634c81565dbb09a1680c220ed2c1` |

Validation of these bytes, on this machine:

| Check | Result | Log |
|---|---|---|
| auval `aufx Frct SwLb` | AU VALIDATION SUCCEEDED, version 0.3.0 | [auval-presets-P1.txt](evidence/auval-presets-P1.txt) |
| pluginval 1.0.4, strictness 10, AU | SUCCESS, v0.3.0 loaded. One warning, "Current program is -1", as in the P0 and P1 logs | [pluginval-au-presets-P1.txt](evidence/pluginval-au-presets-P1.txt) |
| pluginval 1.0.4, strictness 10, VST3 | SUCCESS | [pluginval-vst3-presets-P1.txt](evidence/pluginval-vst3-presets-P1.txt) |

For auval and the AU run of pluginval, the candidate AU was installed in place of the P1
AU, then P1 was put back and verified (tree `7798…`, auval reports 0.2.0). Each time
the installed AU changed, auval's first run still reported the previous version (the
system's component cache). Only the second run, which reported the right version,
counts.

Not covered by this record: Windows and Linux builds of this source (CI runs on the
pull request), a DAW session save and reopen, and any listening. The listening is in
[PRESET-AUDITION-CHECKLIST.md](PRESET-AUDITION-CHECKLIST.md).

## Candidate 0.3.1-presets

Only Stutter, Shatter and Degraded Memory differ from 0.3.0-presets. The seven approved
presets' values are byte-identical.

| | |
|---|---|
| Record | [ops/releases/0.3.1-presets/manifest.json](../ops/releases/0.3.1-presets/manifest.json), class `audition` (manifest SHA-256 `509a530a5559c0d656752d2f029747539c808af0a122c20faa1a0eb516bc00b1`) |
| Source | `b95d28c`, clean tree. Version 0.3.1. The manifest was written at `38a86ac`, which adds evidence, documents and test texts only |
| Build | 2026-12-13 22:03:48–22:04:23Z, `build/`, Release, arm64, macOS deployment target 11.0, Apple clang 21.0.0, ad-hoc linker signature. `ctest`: 5 of 5 suites pass, `p0_reference` included |
| Preserved at | `auditions/p1-presets-r2-candidate-20261213/` (not in Git) |
| Local archive | Supplement `auditions/archive/fracture-auditions-20261213-r2.tar.zst` (not in Git), SHA-256 `054de9d42b30ab88ea425d5897e7082c610655f77b070604206d338bfb608fe5`, holding this candidate only; it extends the first archive, which is unchanged. Its manifest, `fracture-auditions-20261213-r2.manifest.json`, gives the source revision and checksums. On 2026-12-13 both archives were restored into one empty folder: all nine audition bundles (P0, P1, 0.3.0, 0.3.1) matched their committed tree listings and executable digests, and the whole tree (67 files, 52 folders, 9 executables) matched the originals; one appended byte made the check fail. `shasum -c SHA256SUMS` passes for both archives, manifests and verifiers. **A verified local archive on the same disk, not an independent off-device backup.** Nothing was uploaded |
| Installed | Yes, since 2026-12-13 22:20Z, at the owner's request, in place of 0.3.0-presets: tree `2b7b2ae81538…`, auval passed three times, reporting 0.3.1. 0.3.0 stays preserved in `auditions/p1-presets-candidate-20261213/` and in the local archive, for the rollback in the [checklist](PRESET-AUDITION-CHECKLIST.md). P1 stays at `~/FRACTURE-P1-aside/` |

| Bundle | Executable SHA-256 | Whole-tree digest ([listings](../ops/releases/0.3.1-presets/)) |
|---|---|---|
| AU `FRACTURE.component`, version 0.3.1 | `ad866918a83d5e5d12097baa11958cd04643fec241b9172ba250ded50ddd8f95` | `2b7b2ae81538db90847a522c1116c72832d0a66d7f9bc100f69f8894189b807f` |
| VST3 `FRACTURE.vst3` | `f0212308081bde315127b837525db389c9421b38f13c3bcff7ec7feff7e0d449` | `d6fba3780a3f50c59787c3b1432f08df14d93f3c3d5f690c01f9b07e3467d66e` |

Validation of these bytes, on this machine:

| Check | Result | Log |
|---|---|---|
| auval `aufx Frct SwLb` | AU VALIDATION SUCCEEDED, version 0.3.1 | [auval-presets-r2.txt](evidence/auval-presets-r2.txt) |
| pluginval 1.0.4, strictness 10, AU | SUCCESS, v0.3.1 loaded. One warning, "Current program is -1", as before | [pluginval-au-presets-r2.txt](evidence/pluginval-au-presets-r2.txt) |
| pluginval 1.0.4, strictness 10, VST3 | SUCCESS, v0.3.1 | [pluginval-vst3-presets-r2.txt](evidence/pluginval-vst3-presets-r2.txt) |

For the AU checks the candidate was installed in place of 0.3.0 for a few minutes, then
0.3.0 was put back and verified. The first two auval runs after the swap still reported
0.3.0, the system's component cache; after touching the bundle and listing components,
the next two reported 0.3.1, and only those count. Not covered: Windows and Linux builds
of this source (CI on the pull request), a DAW session save and reopen, and listening.

## Owner decisions, third round (2026-12-13)

- **Approved.** Stutter, Shatter and Degraded Memory as revised in 0.3.1-presets. All ten
  presets are now approved; their settings are frozen.
- **Default.** Fracture.
- **Host program list.** Still deferred to final preset management.

## Owner decisions, second round (2026-12-13)

- **Approved, settings frozen.** Fracture, Tape Echo, Afterglow, Celestial,
  Displacement, Resonance and Suspension.
- **Revised.** Stutter (a slapback, not a stutter), Shatter (late, too close to
  Fracture) and Degraded Memory (good sound, late). Parameter changes only, the DSP
  untouched; the round was timeboxed to 45 minutes.

## Owner decisions (2026-12-13)

- **Default.** Fracture stays the default preset.
- **Host program list.** Deferred until the final preset-management development. The
  list stays in the editor only, and `getNumPrograms()` stays 1.
- **Resonance.** Kept, with its corrected description and measured behaviour.
- **Seed taps.** Not to be investigated yet. Recorded as a later timeboxed
  investigation, with a 30-minute initial limit.
- **The bank.** The owner auditions all ten presets in Logic Pro, Suspension in all
  four media, and gives feedback on each. Keep, retune or replace follows from that.
- **Blender.** No Blender development until the preset audition is complete.
