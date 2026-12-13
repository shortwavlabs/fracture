// FRACTURE — deterministic scenarios shared by the upstream oracle and the
// engine tests. Native cadence, native units: no pot laws, no resampling.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#ifndef FRACTURE_TESTS_SCENARIOS_H_
#define FRACTURE_TESTS_SCENARIOS_H_

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

#include "beads/dsp/processor.h"

namespace scenarios {

struct Controls {
  beads::Parameters p;
  beads::ModulatedParameter density;
  beads::Processor::MixParameters mix;
  beads::SeedButtonState seed;
  bool freeze;
};

struct Scenario {
  std::string name;
  beads::Processor::Media media;
  bool mono;
  int rate;      // processor I/O cadence
  int quantum;   // firmware block size, rate / 4000
  float seconds;
  // Native-unit settings (randomization amounts are attenuverter values).
  float density, time, size, shape, pitch_semitones;
  float time_amount, size_amount, shape_amount, pitch_amount;
  float feedback, dry_wet, reverb;
  float freeze_from_s;   // < 0: never
  float seed_period_s;   // > 0: gated, one-block SEED press every period
};

inline std::vector<Scenario> All() {
  using P = beads::Processor;
  //  name, media, mono, rate, quantum, seconds,
  //  density, time, size, shape, pitch, t_amt, s_amt, sh_amt, p_amt,
  //  feedback, dry_wet, reverb, freeze_from, seed_period
  return {
    {"digital_granular", P::MEDIA_DIGITAL, false, 48000, 12, 3.0f,
     0.70f, 0.30f, 0.60f, 0.40f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.30f, 0.60f, 0.30f, -1.0f, 0.0f},
    {"digital_random_mono", P::MEDIA_DIGITAL, true, 48000, 12, 3.0f,
     0.80f, 0.40f, 0.50f, 0.60f, 7.0f, 0.30f, -0.30f, -0.20f, 0.20f,
     0.40f, 0.70f, 0.20f, -1.0f, 0.0f},
    {"digital_freeze_seed", P::MEDIA_DIGITAL, false, 48000, 12, 3.0f,
     0.50f, 0.50f, 0.70f, 0.30f, -12.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.20f, 0.80f, 0.20f, 1.0f, 0.25f},
    {"digital_delay", P::MEDIA_DIGITAL, false, 48000, 12, 4.0f,
     0.30f, 0.50f, 1.00f, 0.50f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.50f, 0.60f, 0.10f, -1.0f, 0.0f},
    {"vintage_granular", P::MEDIA_VINTAGE_DIGITAL, false, 32000, 8, 3.0f,
     0.70f, 0.30f, 0.60f, 0.40f, 5.0f, 0.10f, 0.0f, 0.0f, 0.0f,
     0.30f, 0.60f, 0.30f, -1.0f, 0.0f},
    {"clean_tape_granular", P::MEDIA_CLEAN_TAPE, false, 48000, 12, 3.0f,
     0.70f, 0.30f, 0.60f, 0.40f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.30f, 0.60f, 0.30f, -1.0f, 0.0f},
    {"dirty_tape_mono", P::MEDIA_DIRTY_TAPE, true, 24000, 6, 3.0f,
     0.70f, 0.30f, 0.60f, 0.40f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
     0.30f, 0.60f, 0.30f, -1.0f, 0.0f},
    {"feedback_extreme", P::MEDIA_DIGITAL, false, 48000, 12, 10.0f,
     0.90f, 0.20f, 0.80f, 0.50f, 12.0f, 0.50f, 0.50f, 0.50f, 0.50f,
     1.00f, 1.00f, 1.00f, -1.0f, 0.0f},
  };
}

inline void MakeControls(const Scenario& s, int block, Controls* c) {
  auto set = [](beads::RandomizedParameter* r, float base, float amount) {
    r->base = base;
    r->attenuverter = amount;
    r->cv = 0.0f;
    r->has_cv = false;
  };
  set(&c->p.time, s.time, s.time_amount);
  set(&c->p.size, s.size, s.size_amount);
  set(&c->p.shape, s.shape, s.shape_amount);
  set(&c->p.pitch, s.pitch_semitones, s.pitch_amount);
  c->p.monophonic_mode = false;
  c->density.base = s.density;
  c->density.cv = 0.0f;
  c->mix.feedback = s.feedback;
  c->mix.dry_wet = s.dry_wet;
  c->mix.reverb_amount = s.reverb;
  c->mix.output_gate = false;

  const double t = double(block) * s.quantum / s.rate;
  c->freeze = s.freeze_from_s >= 0.0f && t >= s.freeze_from_s;
  if (s.seed_period_s > 0.0f) {
    const int period_blocks = int(s.seed_period_s * s.rate / s.quantum);
    c->seed = (block % period_blocks) == 0 ? beads::SEED_BUTTON_STATE_ON
                                           : beads::SEED_BUTTON_STATE_OFF;
  } else {
    c->seed = beads::SEED_BUTTON_STATE_LOCKED;
  }
}

// Plucked tones with noise, from a private generator (never stmlib::Random,
// which belongs to the engine under test).
class Input {
 public:
  explicit Input(int rate) : rate_(rate) {}
  beads::FloatFrame Next() {
    const double t = double(n_++) / rate_;
    const double note = std::fmod(t, 0.5);
    const double freq = (int(t / 0.5) % 2) ? 220.0 : 329.63;
    const double env = std::exp(-note * 6.0);
    lcg_ = lcg_ * 1664525u + 1013904223u;
    const double noise = (double(lcg_ >> 8) / 16777216.0 - 0.5) * 0.02;
    beads::FloatFrame f;
    f.l = float(0.5 * env * std::sin(2.0 * M_PI * freq * t) + noise);
    f.r = float(0.5 * env * std::sin(2.0 * M_PI * freq * 1.003 * t) - noise);
    return f;
  }

 private:
  int rate_;
  uint64_t n_ = 0;
  uint32_t lcg_ = 12345u;
};

inline int NumBlocks(const Scenario& s) {
  return int(s.seconds * s.rate) / s.quantum;
}

}  // namespace scenarios

#endif  // FRACTURE_TESTS_SCENARIOS_H_
