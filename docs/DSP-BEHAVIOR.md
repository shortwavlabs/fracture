# FRACTURE DSP behaviour: what is established

This page gathers what preset development and the Freeze investigation established about
the DSP FRACTURE wraps: upstream Beads at eurorack `f4cfa76`, under
`third_party/eurorack/beads/dsp/`. Upstream DSP is unchanged apart from the portability
patches in [UPSTREAM-MODIFICATIONS.md](UPSTREAM-MODIFICATIONS.md). This page records
behaviour; it changes nothing. The detailed records are:

- [PRESETS.md](PRESETS.md), with [presets-P1.txt](evidence/presets-P1.txt),
  [presets-P1-review.txt](evidence/presets-P1-review.txt) and, for the second preset
  round, [presets-r2.txt](evidence/presets-r2.txt)
- [P1-freeze-investigation.md](evidence/P1-freeze-investigation.md), with
  [freeze-P1.txt](evidence/freeze-P1.txt)
- [P1-verification.md](evidence/P1-verification.md), for the input stage, bypass and tails

Every statement carries one of four labels:

| Label | Meaning |
|---|---|
| **Source** | Read in the pinned code (file and line given) or in the Beads manual (marked "manual"). The code governs where the two differ |
| **Measured** | Measured in FRACTURE's tests, on macOS arm64 at 48 kHz unless stated, with the record named. The stimuli are synthetic: a plucked-string phrase, a strummed chord, bursts and noise. No real guitar |
| **Guitar** | What it means for playing guitar through FRACTURE. Inference unless it says measured; only the owner's audition can confirm it |
| **Open** | Not established |

Knob values are raw positions from 0 to 1. The editor shows them as percentages.

## 1. Signal path and media

- **Source.** Each medium runs its own core at a fixed rate: Digital 48 kHz, Vintage
  Digital 32 kHz, Clean Tape and Dirty Tape 24 kHz (`processor.cc:46-49`). FRACTURE
  bridges the host rate to it with its own resamplers.
- **Source.** Mix law (`processor.cc:211-215`): dry = (1 − m)(1 + m) · 0.75 and
  wet = m(2 − m) · 1.5. Fully dry, the output is 0.75 × the input (−2.5 dB). The wet
  fades over 0.75 s when entering or leaving delay mode.
- **Source.** Wow and flutter exist only in Dirty Tape.
- **Source** (`src/engine/pot_laws.h:53-73`, transcribed from upstream
  `beads/cv_reader.h`, `PotChannel::Process`). Two knob laws are not linear:
  - The four randomizers (Time, Size, Shape and Pitch Random) are off at the centre,
    with a dead zone of ±0.03. With v = position − 0.5, the amount is
    (2/0.47) · v · (|v| − 0.03). So 0.62 gives +5 %, 0.65 +8 %, 0.70 +14 % and 0.85 +48 %.
  - Pitch is quantised: |2 · position − 1| × 6 steps through 0, 1, 3, 4, 7, 12 and
    24 semitones. Each value holds over the first third of its step and crossfades
    over the rest. So 0.93 gives exactly +12 and 0.07 exactly −12 semitones.
- **Measured** ([P1-verification.md](evidence/P1-verification.md), D2). At Mix 0, engaging
  bypass raises the level by about 2.5 dB. Upstream is kept; the owner's decision is open.
- **Measured** (P1, B7). Input above 0 dBFS is clipped, as in upstream with AUTO GAIN
  off:
  - hard clip at full scale in Digital and Vintage Digital;
  - a dynamic soft clip in Clean Tape once the input peaks above about −3.3 dBFS;
  - always a soft clip in Dirty Tape: `0.95 · SoftClip(x + 0.05) − 0.05`, from
    `gain_control.cc`.
- **Measured** (P1). Dirty Tape's soft clip turns silence into a small negative input. Its
  tape model replays that as a constant floor: −55 dBFS RMS in P1's tail test, and
  −62 dBFS with Fracture's settings in the preset runs. The two tests' conditions differ;
  see each record. The owner keeps the
  saturation ("Preserve this character"). Removing the DC offset is still open.
- **Measured** (P1, B3). AUTO GAIN also boosts the dry path. A −6 dBFS pluck after 30 s
  of silence peaked at +15.6 dBFS in its first 100 ms, unclipped: upstream's automatic
  path has no clip.
- **Measured** (P1, C1). Latency is constant per rate: 85, 92, 166, 180, 327 and 355
  samples at 44.1, 48, 88.2, 96, 176.4 and 192 kHz.
- **Guitar.** A guitar through an interface cannot exceed 0 dBFS; a plug-in before
  FRACTURE can. With silence in, Dirty Tape leaves a faint floor rather than digital
  silence.

## 2. Granular mode

- **Source** (`trigger_generator.cc:42, 255-305`). Density sets the grain triggers:
  - below 0.48, regular grains at 130.81 · 2^(−192d/12) Hz: 130.81 (C3) fully left,
    halving every 0.0625 of the knob, 8.2 a second at 0.25. One semitone is 1/192 ≈
    0.0052 of the knob;
  - above 0.52, random grains at half that rate, mirrored: 65.4 a second on average fully
    right, 21.6 at 0.90, 7.1 at 0.80;
  - between 0.48 and 0.52 the clock stops. With Seed Mode Continuous there are no
    grains; in Gated mode each Seed press starts one grain.
  - In Gated mode the grain clock runs only while Seed is held (line 95).
- **Source** (`granular_player.h:97-104`). Grain length from Size (s):
  - below s = 1/3 the grains play reversed, and they get longer towards fully left;
  - at s = 1/3 they are shortest, 2^(−9) × 4 s ≈ 7.8 ms;
  - above 1/3 they lengthen again, up to 4 s.
  - At Size 0.05 a reversed grain lasts about 0.68 s.
  - The manual describes Size as running from about 30 ms near 11 o'clock to 4 s.
- **Source** (`granular_player.h:116-122`). Each new grain's amplitude is
  1/√(active grains + 1).
- **Source** (`delay_grain.h:72-100`). A grain starts a distance behind the write head
  set by Time and its randomizer. With Time Random centred, every grain starts at the
  same distance.
- **Measured, with an inferred mechanism** ([presets-P1-review.txt](evidence/presets-P1-review.txt)).
  - Regular, long, reversed grains started every T make a comb at 1/(2T). Each output
    moment sums the newest audio at points 2T apart (inference from the reverse
    playback).
  - At Density 0 and Size 0.05 (the Resonance preset) that is 65.4 Hz (C2). White noise
    in gives an output autocorrelation of 0.41 at 15.29 ms.
  - A first comb test, against the midpoints between harmonics of 130.8 Hz, read about
    0 dB because those midpoints are themselves harmonics of 65.4 Hz. An earlier
    "10.8 dB comb depth" was only the ripple of a noise spectrum. Both are withdrawn.
- **Measured** (presets). With a 220 Hz tone in, Celestial's octave up measured −3.7 dB
  and Displacement's octave down +2.4 dB, each against the fundamental.
- **Guitar.** Resonance's comb pitch is set by Density, not by what is played: one
  semitone per 0.0052 of the knob. Each note swells backwards for about the grain's
  length.

## 3. Delay mode

- **Source** (`processor.cc:37, 113-118`). Delay mode turns on when Size goes above 0.99
  and off when it falls below 0.98, through a 1.5 s transition.
- **Source** (`delay_controller.cc:220-231`). With Seed Mode Continuous, Density sets the
  delay:
  - the delay is max delay × 2^(−|d − 0.5| × 18), so the further from centre, the
    shorter, down to 1/512 of the medium's maximum at either end;
  - right of centre a second tap at 0.77 of the delay is faded in.
- **Source** (`delay_controller.cc:313-346`). Time multiplies the delay by 1 to 16, in
  integer steps with a short crossfade between neighbours.
- **Source** (`delay_controller.h:77-81, 142-155`). Shape gates each repeat with an
  envelope that runs once per delay period:
  - at 0 the gate is fully open; up to 0.2 it blends towards a triangle;
  - above 0.2 it is a triangle whose peak moves through each period: at the start
    (instant attack, then a decay over the whole period) at 0.2–0.4, the middle at 0.6,
    and the end (a slow swell, then a cut) at 1.
- **Measured** ([PRESETS.md](PRESETS.md)). The shortest delay is 20 ms in Digital and
  40–70 ms in the other media. Tape Echo (Density 0.82) repeats near 320 and 410 ms.
  Stutter at 0.15 (Vintage Digital, 0.3.0) repeated every 200 ms; at 0.87 (0.3.1) its
  two taps sit near 125 and 160 ms. More in [section 9](#9-wet-onset-and-rhythmic-repeats).
- **Guitar.** Delay mode cannot make high, bell-like combs. Echoes start at slapback
  length.

## 4. Feedback

- **Source** (`granular_processor.h:286-312`). How feedback mixes into what is written
  depends on the buffer's resolution:
  - Digital (16-bit): previous output × feedback² × a maximum gain, 1.5 in delay mode
    and 3 in granular mode;
  - Vintage Digital and Clean Tape (12-bit) and Dirty Tape (8-bit): linear in feedback,
    then limited, scaled (1.3 for 12-bit, 1.75 for 8-bit) and soft-clipped.
  - Resolutions per medium: `processor.h:166-188`.
- **Source** (`granular_processor.h:300-313`, `delay_line.h:296-322`). While frozen
  nothing is written, so Feedback has no effect. Read from the code, not measured.
- **Measured** (presets). In delay mode the loop switches from stable to self-oscillating
  over a narrow step of Feedback:
  - 0.20–0.25 in Digital at Density 0.03 (a 22 ms delay);
  - 0.30–0.40 at 0.3.0 Stutter's setting (Density 0.15) in Vintage Digital.
  - Above the step the limiter holds the level and ducks the dry guitar, by up to 19 dB
    in Digital.
- **Open.** The cause of that step. In Digital the feedback coefficient at 0.25 is only
  0.25² × 1.5 ≈ 0.09, so that law alone does not explain it. What the rest of the loop
  adds was not measured.
- **Measured** (presets). Tape Echo (Clean Tape, 320 ms) did not run away up to Feedback
  0.60.
- **Guitar.** At short delays, raise Feedback in small steps: past the step it swells
  into oscillation and pushes the dry guitar down.

## 5. Freeze

- **Source** ([P1-freeze-investigation.md](evidence/P1-freeze-investigation.md) §2).
  - Freeze stops writing into the buffer; grains keep running over what is held, with
    every grain control active.
  - The first 256 input frames go to a side tail, crossfaded in on release to avoid a
    click. Writing resumes at the frozen position.
  - In delay mode, Freeze loops slices of the held buffer and Time picks the slice.
  - A quality or input-layout change waits until Freeze is released, as the manual
    describes.
  - It is not a spectral freeze or a freeze reverb.
- **Source** (FRACTURE). A restored session starts with Freeze off, and the buffer is not
  saved. The hardware does save a buffer frozen for more than 10 s. A preset recall turns
  Freeze off.
- **Measured** ([freeze-P1.txt](evidence/freeze-P1.txt)).
  - While frozen, the input is ignored: the output is bit-identical with a probe or
    silence in, in all four media.
  - The frozen sound holds steady for 20 s.
  - Time still moves the grains while frozen.
  - The bit-exact oracle comparison covers Freeze in Digital only.
- **Measured** (Freeze investigation). How smooth the frozen sound is depends on the grain
  settings. Fluctuation is the spread of 50 ms RMS windows, in Digital:

  | Setting | Fluctuation |
  |---|---|
  | Plug-in defaults (Density 0.90, Size 0.55, Shape 0.40) | 9.9 dB |
  | Slow regular grains (Density 0.25) | 35.9 dB (gaps) |
  | Long regular grains (Density 0.25, Size 0.75, Shape 0.70), Time Random centred | 0.2 dB, but A2 is thinned by about 12 dB |
  | The same, Time Random 0.70 (+14 %) | 3.2 dB, the four notes balanced |

- **Measured** ([PRESETS.md](PRESETS.md), Suspension). The last setting, as the
  Suspension preset (with Mix 0.70 and Reverb 0.40), in all four media. A 40 s chord,
  then Freeze with silence in. "Before" is the whole output, dry and wet, over the 10 s
  before Freeze with the chord still sounding; "frozen" is the output with silence in.
  This is not the wet-only comparison of the Open item below.

  | Medium | Fluctuation | Frozen (before) | Notes A2 E3 A3 C♯4 |
  |---|---|---|---|
  | Digital | 2.9 dB | −22.2 dBFS (−22.6) | −26 −26 −25 −25 |
  | Vintage Digital | 3.1 dB | −25.9 dBFS (−23.9) | −28 −29 −31 −29 |
  | Clean Tape | 3.3 dB | −23.4 dBFS (−22.3) | −27 −27 −26 −27 |
  | Dirty Tape | 3.1 dB | −24.3 dBFS (−23.0) | −27 −30 −27 −28 |

- **Measured** (P1, D1). With 40 s of input before Freeze, a held Freeze sustains past
  60 s in every medium. Frozen after only 5 s, it fell silent after 2.5 s in Vintage
  Digital and 1.2 s in Clean Tape. The inference is that the grains read buffer the input
  had not reached yet.
- **Measured** (P1). Dirty Tape's buffer lasts 32 s. With the randomizers at maximum,
  some seeds read only still-empty buffer after 8 s of input.
- **Open.** At the plug-in's defaults, wet only, the frozen sound of the tape media
  measured 6–7 dB quieter than before Freeze (Clean Tape −35.3 against −29.0 dBFS, Dirty
  Tape −37.0 against −29.8). The cause is not established. At Suspension's settings it
  was not measured like for like (wet only). In the comparison above, a different pair,
  the frozen level is within 2 dB of the level before Freeze in every medium. With longer grains the tape media are
  louder than Digital, so this may depend on which part of the decaying strums the
  grains read. That is an inference.
- **Guitar.** Play into the buffer before freezing: at least 30 s, or as long as the
  medium's buffer (32 s in Dirty Tape). A freeze right after loading the plug-in or
  changing the medium may hold little. For a pad, use long, overlapping, soft grains with
  a little Time randomness; Reverb blurs the grain edges (not measured).

## 6. Seed

- **Source** (`src/engine/engine.cpp:103-106`, `delay_controller.cc:119, 186-187, 205-216`).
  Seed has three states:
  - Continuous, upstream's LOCKED;
  - Gated, released, upstream's OFF;
  - Gated, pressed, upstream's ON.
- **Source** (`trigger_generator.cc:255-305`). In granular mode, Gated runs the grain
  clock only while Seed is held. With Density in the 0.48–0.52 gap, each press is a
  single grain. Continuous runs the clock all the time.
- **Source** (same). In delay mode, Gated hands the delay to the tap clock:
  - a tap is a press from OFF;
  - the editor's first press switches Continuous to Gated, so it is not itself a tap;
  - Density × 20 indexes upstream's ratio table (`delay_controller.cc:80-106`) and
    crossfades between neighbours: from 1/16 of the tapped interval up to 1 in powers of
    two left of centre, then down through 1/2, 1/3, 1/4, 1/6, 1/8, 1/10 and 1/12 to 1/16
    right of centre. Time multiplies the result;
  - Continuous gives the delay back to Density.
- **Measured** (P1, D4). Seed under automation is deterministic. A press takes effect in
  the host block where it changed, so with 1024-frame blocks taps and gated grains can
  move by up to 21 ms.
- **Measured** ([presets-P1-review.txt](evidence/presets-P1-review.txt)).
  - Four presses 500 ms apart gave Tape Echo 50 ms repeats and Stutter 60 ms: fractions
    of the interval at their Density.
  - After a recall, the repeats matched the untapped preset's exactly.
  - Tapping while playing stayed safe: finite, no clipping, no silence.
- **Open** (to be timeboxed later, 30 minutes at first, by the owner's decision). Two or
  three presses often set the wrong delay. At Density 0.5, where the delay should equal
  the interval:

  | Presses | 250 ms apart | 500 ms apart | 1000 ms apart |
  |---|---|---|---|
  | 2 | 245 ms | none | 495 ms |
  | 3 | none | 495 ms | 1000 ms |
  | 4 | 250 ms | 500 ms | 995 ms |

  Four presses were right in every case measured. Whether upstream's tap clock or
  FRACTURE's Seed handling causes this, and whether the module behaves the same, is not
  established.
- **Guitar.** Taps set the delay to the tempo only where Density selects ratio 1: roughly
  0.40–0.55, read from the ratio table, not measured. At the delay presets' Density they
  shorten the repeats a lot.

## 7. Level, tails and idle

- **Measured** ([PRESETS.md](PRESETS.md)). Loudness is K-weighted, over a 20 s test
  phrase. Fracture measures −27.4 LUFS, 2.3 dB under its own dry signal. A plain dry
  path is therefore already about +2.3 dB, which leaves delay presets room only for
  moderate repeats inside the ±4 dB window. All ten presets are inside it. The loudest is
  Afterglow, +3.3 dB against Fracture, and the highest peak Stutter's, −7.8 dBFS.
- **Measured** (P1, D1). Seconds until the output falls below −90 dBFS:

  | Medium | Default settings | Reverb at maximum |
  |---|---|---|
  | Digital | 2.5 | 10.8 |
  | Vintage Digital | 7.4 | 32.5 |
  | Clean Tape | 11.9 | 19.4 |
  | Dirty Tape | never (its floor) | never |

  - Delay mode at Feedback 0.9 and a held Freeze both last past 60 s.
  - The host is told 40 s.
- **Measured** (presets). The tail and idle criterion is −70 dBFS, or the medium's own
  floor + 3 dB where the floor is higher (Dirty Tape, about −62 dBFS). Every preset
  passes it.

## 8. Numerics across platforms

- **Measured** (P1, A4). Within one platform, renders are bit-identical across block sizes
  and runs. Between arm64 and x86-64 they differ: arm64 clang fuses multiply-adds. Random
  grain scheduling turns tiny differences into decorrelated output in busy settings. Each
  architecture has its own reference.
- **Open.** Why 48 of the 72 renders still differ between arm64 and x86-64 with fused
  multiply-add turned off.

## 9. Wet onset and rhythmic repeats

From the second preset round (2026-12-13): the owner heard Shatter's and Degraded
Memory's wet output arrive late, and Stutter as a slapback. Record:
[presets-r2.txt](evidence/presets-r2.txt), source `b95d28c`.

### Where a grain reads from

- **Source** (`delay_granular_player.h:57-62`). A grain starts Time × the buffer behind
  the newest audio: position = Time × (duration − 2 × safety) + safety.
- **Source** (`delay_line.h:251, 287`). The duration is the whole buffer, fixed when the
  medium is set up. It does not grow with the audio written so far.
- **Source** (`randomized_parameter.h:104-140`). With no CV and a positive random amount
  a, a value is base × (1 − a) + U × a, with U uniform in [0, 1]. Time Random therefore
  spreads the read position uniformly over [Time × (1 − a), Time × (1 − a) + a] of the
  buffer.
- **Source** (`processor.h:39-51, 166-188`; `granular_processor.h:381-382`). The buffers
  hold 768,000 bytes: Digital 16-bit, Vintage Digital and Clean Tape 12-bit, Dirty Tape
  8-bit. A mono input uses one line twice as long as each stereo channel. With
  `ENABLE_HARDWARE_24K` defined, Dirty Tape runs at 24 kHz: 768,000 samples, 32 s mono
  (16 s stereo). Digital holds 384,000 mono samples at 48 kHz, 8 s.
- **Measured.** The first wet output after a fresh start matches lowest position ×
  buffer for both media this round measured: Fracture (Digital, Time 0.20) 1.60 s
  against 1.6 s; old Degraded Memory (Dirty Tape, Time 0.45, Time Random +8 %) 13.5 s
  against 13.3 s. Turning only Degraded Memory's Time: 0.52 s at 0 and 0.01, 0.62 s at
  0.02, 1.92 s at 0.05.
- **Open.** The effective lengths of Vintage Digital and Clean Tape. The frame counts
  suggest 10.7 s and 21.3 s mono, but Stutter's measured delays fit a 16 s Vintage
  Digital maximum better. Not needed for this round.

### First audible against fully developed

Measured with intermittent plucks, not a steady tone: groups of one to three plucked
notes (98–247 Hz, 0.3 s apart, each ringing 1.2 s), separated by 2–4.5 s of silence, from
0.5 s to about 30 s. Fresh instance, Mix 1, Reverb 0, mono input. Times are seconds after
the first pluck.

- **First audible.** The first 20 ms window above −45 dBFS.
- **Developed.** The end of the first 2 s window within 3 dB of the 20–30 s level. It
  cannot be below 2.0 s, the window's length.
- **Spread.** Standard deviation of 10 ms levels over 20–30 s, ignoring windows under
  −70 dBFS: a rough measure of how fragmented the texture is.

| Preset (medium) | First, 0.3.0 | First, 0.3.1 | Developed, 0.3.0 | Developed, 0.3.1 | Spread, 0.3.0 | Spread, 0.3.1 |
|---|---|---|---|---|---|---|
| Shatter (Dirty Tape) | 7.82 | **0.22** | 14.25 | **2.50** | 15.6 dB | 15.2 dB |
| Degraded Memory (Dirty Tape) | 13.54 | **0.52** | 13.75 | **2.00** | 13.8 dB | 14.6 dB |
| Fracture (Digital), unchanged | 1.60 | 1.60 | 2.00 | 2.00 | 13.6 dB | 13.6 dB |

The other presets: Tape Echo 0.08, Displacement 0.64, Celestial 1.80, Suspension 1.82,
Resonance 0.04, Stutter 0.00. Afterglow shows nothing here: its Density, 0.50, sits in
the gap where no grains start, and its Mix is 0. What you hear is its reverb, which
this measurement turns off.

- **Measured.** Once the first grain reads audio, the texture develops within about
  0.5–2 s for every preset. The late onset was the read position alone.
- **Measured.** The spread does not show Shatter as more fragmented in 0.3.1 (15.6 dB
  before, 15.2 dB after). The case that it differs more from Fracture rests on the source
  laws: grains of 10–37 ms instead of about 20–60 ms, about 22 a second instead of 7, and
  some reversed. Its Shape, 0.25, is unchanged. Whether it sounds distinct is for the
  audition.
- **Measured.** Shatter, other candidates (first, developed): Time 0.02 with everything
  else unchanged 3.02, 3.50; Density 0.85, Size 0.40, Shape 0.15, Time Random +23 %
  0.74, 2.25. Density 0.90 started fastest.
- **Guitar.** Presets meant to answer the playing need Time near 0. Time well above 0
  in a long medium plays back what was played many seconds ago, and nothing at all
  until the buffer has run that far. That is useful for an ambient wash, not for a
  responsive effect. On a stereo input every figure above halves.

### Stutter: a slapback, and what changes it

Repeat figures are for one staccato pluck at 196 Hz, at the preset's Mix, against the
dry note. Where the pluck falls matters: a preset recall into delay mode starts a 1.5 s
transition ([section 3](#3-delay-mode)), and plucks inside it read differently. The
transition item under Open below covers that.

- **Measured** (pluck 0.5 s after recall, inside the transition). The 0.3.0 Stutter
  (Density 0.15, Shape 0.65, Feedback 0.25, Mix 0.22): one repeat 3 dB under the note,
  then the next 40 dB under. One echo is a slapback. Not re-measured after the
  transition.
- **Source** (`delay_controller.h:77-81, 142-155`). Shape 0.65 puts the gate's peak
  mid-period, which smears each repeat into a swell. Shape 0.2–0.4 gives an instant
  attack.
- **Measured** (pluck at 3 s, after the transition). The 0.3.1 settings (Density 0.87,
  Shape 0.20, Feedback 0.25), measured at Mix 0.30: repeats about 0, 6 and 28 dB under
  the note, each with an instant attack. Density 0.13, Shape 0.25, Feedback 0.30, Mix
  0.40: +1, −3, −25 dB. No setting tried gives more than two clear feedback repeats
  after the transition without reaching the feedback step ([section 4](#4-feedback)).
- **Measured.** Frozen after a phrase, the loop is chopped. The loudest and quietest
  parts of each period are 19 dB apart at the 0.3.1 settings, and 33–35 dB apart at
  Density 0.13 with Shape 0.20–0.25. Moving right of centre cost chop depth, not
  repeats.
- **Measured.** In the qualification at Mix 0.25, the first repeat is 1.9 dB under the
  note, peak −2.8 dBFS, +3.8 dB against Fracture.
- **Measured.** Left of centre, every candidate with Shape 0.45 or less peaked above
  0 dBFS (+0.5 to +1.9 dBFS) 10 ms after the first pluck of a fresh instance, even at
  Feedback 0.10. That is too early for any repeat. With Shape 0.65 none did. Right of
  centre, Feedback 0.30 still peaked (+0.1 to +1.0 dBFS) and Feedback 0.25 did not
  (−1.6 dBFS at Mix 0.30). The no-clip criterion rules the others out.
- **Guitar.** A sustained beat repeat comes from Freeze, which loops the current slice
  chopped by the same gate. Feedback alone gives two clear repeats. Without Freeze, a
  recognisable stutter is only partly met; whether that is enough is the owner's call.
- **Open.** Inside the first 1.5 s after a delay-mode preset recalls on a fresh instance,
  three readings differ, all with the pluck there and none after it:
  - the dry reference reads about −5 dB instead of about −19;
  - the repeats read stronger: −5, −5, −4 dB instead of +1, −3, −25 at Density 0.13;
  - low-Shape settings peak above 0 dBFS.

  Probably one phenomenon, the transition overlapping the first note. Not investigated
  (timebox).

## Unresolved questions, together

None of these is being worked on. They are tracked as outstanding items in
[ROADMAP.md](ROADMAP.md#outstanding-items-for-later-milestones).


1. Why fewer than four Seed presses set a wrong delay. Timeboxed later, 30 minutes at
   first.
2. Why the tape media's frozen sound is 6–7 dB quieter at the defaults (wet only), and
   whether that happens at Suspension's settings in a like-for-like comparison.
3. What causes the narrow feedback step at short delays.
4. The remaining arm64 / x86-64 render differences.
5. The effective buffer lengths of Vintage Digital and Clean Tape.
6. The first 1.5 s after a delay-mode preset recalls on a fresh instance: an inflated
   dry reference, stronger repeats and, at low Shape, peaks above 0 dBFS, all with the
   first note inside the transition.
7. Owner decisions, not technical questions: Dirty Tape's DC offset, the clip above
   0 dBFS in Digital, and the +2.5 dB bypass step at Mix 0.
