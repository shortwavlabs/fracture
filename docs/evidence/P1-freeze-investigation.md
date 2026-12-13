# Freeze investigation (2026-12-13)

**Question.** After auditioning candidate 0.2.0-p1, the owner reported that Freeze did not
behave as expected: they expected something like a freeze reverb. Is this upstream
behaviour or an integration defect? No Beads module was available for comparison.
Timeboxed to 30 minutes; it took 14 (19:11–19:25 UTC). The owner's audition results are recorded
separately, in [P1-verification.md](P1-verification.md#owner-audition-of-p1-subjective).

**Verdict: upstream behaviour, no integration defect found.** Beads's Freeze stops
recording into the buffer and keeps the grains running over what is held, with every
grain control still active. It does not hold a sustained snapshot of the sound the way a
freeze reverb does. How smooth the frozen sound is depends on Density, Size, Shape and the
Time randomizer. At the plug-in's default settings it is made of short, irregular grains
whose level jumps; with long, overlapping, soft grains read from slightly varying places
it is steady (settings below). No corrective change is proposed.

## 1. What the official documentation says

The Beads manual ([pichenettes.github.io/mutable-instruments-documentation/modules/beads/manual](https://pichenettes.github.io/mutable-instruments-documentation/modules/beads/manual/)),
read on 2026-12-13, paraphrased:

- FREEZE is latching and disables recording of the incoming audio into the buffer; Beads
  otherwise records continuously.
- While frozen, the quality and mono/stereo settings cannot change.
- In delay mode (SIZE fully clockwise), Freeze loops one slice of the buffer continuously;
  TIME chooses the slice.
- The manual says nothing about granular mode while frozen beyond the above, and
  describes no freeze-reverb behaviour. The reverb is a separate effect.
- Its smooth-sound setting for checking feedback: DENSITY at 9 o'clock (overlapping
  grains, continuous sound), SHAPE at 2 o'clock for a smooth envelope, SIZE at 12, TIME
  fully counter-clockwise, randomizers at 12.
- DENSITY at 12 o'clock generates no grains. Clockwise gives random intervals, and
  counter-clockwise a constant rate. SIZE runs from 30 ms grains at about 11 o'clock to
  4 s, and SHAPE from clicky rectangles to slow attacks.

## 2. The pinned upstream code

Pinned at eurorack `f4cfa76`, under `third_party/eurorack/beads/dsp/`:

- `granular_processor.h:318/335`: every sample is passed to the delay line with the
  freeze flag, `Write(s, *freeze)`.
- `delay_line.h:296-322`: while frozen, nothing is written to the buffer. Only the first
  256 frames of input go to a side tail, which is crossfaded in when recording resumes,
  to avoid a click. On release, writing resumes at the frozen write position.
- Granular mode: a grain starts at a distance behind the write head, set by TIME and
  its randomizer (`delay_grain.h:72-100`). While frozen the head stops, and the grain's
  read speed no longer subtracts the head's movement (`delay_grain.h:81`). Density, Size,
  Shape and Pitch act as usual. So with TIME fixed and its randomizer centred, every
  frozen grain starts at the same place in the held buffer.
- Delay mode, `delay_controller.cc:242-301`: on Freeze the play heads restart and loop
  slices of the held buffer, chosen by TIME. On release the tap envelopes restart.
- Feedback is mixed into the signal that is written (`granular_processor.h:300-313`).
  While frozen nothing is written, so Feedback has no audible effect. This is from
  reading the code, not measured.

## 3. FRACTURE's Freeze path compared

Path: parameter `freeze` → `EngineSettings::freeze` → `Engine` → `BeadsCore`, which sets
the flag for every sample of the block (`beads_core.cpp:99-105`) → upstream
`Processor::Process`. No FRACTURE code acts on Freeze inside the DSP.

The overlay patches touch two files on this path. Neither changes Freeze; see
[UPSTREAM-MODIFICATIONS.md](../UPSTREAM-MODIFICATIONS.md):

- `granular_processor.h`: fixed-size arrays in place of variable-length arrays.
- `delay_controller.cc`: a zero-length slice divides by zero; the result is now 0, the
  value the hardware computes.

Two FRACTURE behaviours concern Freeze outside the DSP:

- A media or input-layout change waits until Freeze is released, as the manual describes
  for the hardware. Changing the medium clears the buffer, so freezing soon after a change
  holds little.
- A restored session starts with Freeze off. The buffer is not saved with the session.
  The hardware does differ here: it backs up a buffer frozen for more than 10 s and
  restores it at power-on. This changes what is held after a restart, not how Freeze
  sounds.

Bit-exact evidence: in the oracle comparison, the integrated core matches unmodified
upstream sample for sample. That comparison includes Freeze engaged, but only in Digital
(`digital_freeze_seed`). The tape media's Freeze is the same upstream code. It is
measured below, not compared with the oracle.

## 4. Measurements: full buffer, sustained chord, all four media

Test `TestFreeze` in [engine_tests.cpp](../../tests/engine_tests.cpp), output in
[freeze-P1.txt](freeze-P1.txt):

- The input is a strummed four-note chord (A2 E3 A3 C♯4) for 40 s, which fills every
  medium's buffer. Freeze is engaged from 40 s to 60 s.
- 48 kHz, wet only (Mix 1, Feedback 0, Reverb 0); Density, Time, Size and Shape at the
  plug-in defaults.
- Once Freeze engages, the input becomes a 1 kHz probe in one run and silence in another.

| Medium | Input ignored while frozen | Frozen wet RMS, at 5–10 s / 15–20 s (before Freeze) | Follows TIME while frozen | 1 kHz probe: frozen / after release |
|---|---|---|---|---|
| Digital | Yes, bit-identical | −27.6 / −27.5 dBFS (−29.4) | Yes | −104.6 / −12.7 dB |
| Vintage Digital | Yes, bit-identical | −28.6 / −28.4 dBFS (−29.6) | Yes | −89.3 / −12.7 dB |
| Clean Tape | Yes, bit-identical | −35.3 / −35.2 dBFS (−29.0) | Yes | −96.7 / −12.7 dB |
| Dirty Tape | Yes, bit-identical | −37.0 / −36.7 dBFS (−29.8) | Yes | −93.4 / −36.5 dB |

Reading the table:

- **Recording stops and the buffer is kept.** For the whole 20 s, the probe run's output
  is bit-identical to the silent run's.
- **Grains go on.** The frozen sound keeps a steady level for 20 s.
- **Grains follow the controls.** Moving TIME from 0.2 to 0.6 at 50 s changed the output
  from that block on.
- **Release resumes recording.** The probe is heard right after release. Dirty Tape's
  lower probe level comes from its wow and flutter spreading the tone around 1 kHz; the
  check there is the contrast, 57 dB.
- **Not explained.** At these settings the tape media's frozen sound is 6–7 dB quieter
  than before Freeze. With longer grains they are louder than Digital (next table). The
  level depends on which part of the decaying strums the grains read, so this is not
  evidence of a defect. That is an inference.

## 5. A smooth, sustained frozen texture

Reported by the test, not checked, over 8 s of frozen sound after the same 40 s chord:

- **Fluctuation:** the standard deviation, in dB, of the RMS of 50 ms windows. Low means
  steady; high means grains with gaps or jumps between them.
- **Notes:** the level near each of the chord's four notes, in 100 ms windows (about
  10 Hz wide). Notes close to each other and to the total level mean the frozen sound
  is the chord. A note well below the others means it has been thinned, or the energy
  is somewhere else (a buzz at the grain rate).

Digital and Dirty Tape are shown. Vintage Digital is within 3 dB of Digital throughout.
Clean Tape follows the same pattern, at levels between the two, except that with Long
regular it fluctuates 1.8 dB and its A2 is 17 dB below the other notes. All four media
are in [freeze-P1.txt](freeze-P1.txt).

| Setting: Density, Size, Shape, Time Random (pot position) | Digital: fluctuation; level; notes A2 E3 A3 C♯4 | Dirty Tape: the same |
|---|---|---|
| Plug-in default: 0.90, 0.55, 0.40, 0.50 | 9.9 dB; −27.8 dBFS; −37 −37 −38 −37 | 7.9 dB; −36.8; −54 −47 −46 −46 |
| Slow regular: 0.25, 0.55, 0.40, 0.50 | 35.9 dB; −30.3; −40 −40 −40 −40 | 33.7 dB; −39.4; −55 −50 −49 −48 |
| Fast regular: 0.10, 0.55, 0.40, 0.50 | 0.3 dB; −28.1; −54 −44 −35 −50 | 0.3 dB; −37.1; −62 −54 −43 −58 |
| Long random: 0.90, 0.75, 0.70, 0.50 | 2.8 dB; −23.8; −26 −27 −27 −28 | 2.9 dB; −32.7; −37 −36 −37 −36 |
| Long regular: 0.25, 0.75, 0.70, 0.50 | 0.2 dB; −21.8; −36 −24 −24 −24 | 0.2 dB; −30.6; −45 −33 −32 −32 |
| **Long regular, Time Random 0.70** | **3.2 dB; −22.2; −26 −26 −26 −25** | **3.2 dB; −24.0; −28 −27 −28 −28** |
| Long regular, Time Random 0.85 | 3.5 dB; −24.4; −27 −28 −28 −28 | 3.4 dB; −24.6; −28 −28 −28 −28 |

What the table shows:

- **Default settings** give short, irregular grains whose level jumps by about 10 dB.
- **Slow regular** grains leave gaps (36 dB).
- **Fast regular** grains are steady, but the notes are uneven and A2 is 26 dB below the
  total: much of the sound is not the chord (inference: a buzz at the grain rate).
- **Long regular** grains with Time Random centred are the steadiest (0.2 dB). Every
  grain replays the same place, though, and the lowest note, A2, is thinned by about
  12 dB.
- **Adding a little Time randomness (0.70)** keeps the sound steady within about 3 dB,
  brings all four notes into balance, and gives the same level in all four media.

Recommended for a sustained frozen texture, after playing for at least 30 s, or for as
long as the medium's buffer lasts. Values as the editor shows them:

- **Density 25 %** (about 9 o'clock): grains at a constant rate. 50 % makes none; above
  50 % the intervals are random.
- **Size 75 %** (about 2 to 3 o'clock): long grains that overlap. Not 100 % ("delay"),
  where Freeze loops one slice.
- **Shape 70 %** (about 2 o'clock): soft attack and release, no clicks between grains.
- **Time Random +14 %** (pot at 0.70, about 2 o'clock): grains read from slightly
  different places, so the held chord stays balanced. At "off" the sound is steadier but
  the lowest note thins; more randomness changed little up to +48 % (pot 0.85).
- **Size, Shape and Pitch randomizers off**, **Pitch 0 st**. **Time** to taste: it
  chooses which part of the held buffer is read.
- **Reverb up** to blur the remaining grain edges into a wash. This is the closest Beads
  comes to a freeze reverb. It is a suggestion to judge by ear, not measured.
- **Feedback** has no effect while frozen (from the code).

Limits of this measurement:

- 50 ms windows cannot see amplitude modulation faster than 20 Hz. The note levels
  catch part of that (fast regular). How these settings sound is not measured: only
  listening decides.
- The input was a synthetic chord, not a guitar.

## Conclusion and follow-up

- No integration defect was found within the timebox, so no corrective change is
  proposed.
- The plug-in's default settings (Density 90 %, Size 55 %, Shape 40 %) suit live
  granular playing. Frozen, they give short, irregular grains whose level jumps, which
  is probably what the owner heard (inference).
- Whether FRACTURE should open with smoother defaults, or offer one "frozen pad"
  starting point, is the owner's product decision. Changing a default changes the
  approved sound of a new instance.
- Suggested check by ear: the recommended settings with the guitar, in each medium,
  with and without reverb, and with Time Random off and at +14 %.
