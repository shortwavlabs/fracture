// FRACTURE — host-rate engine around BeadsCore.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// The Controls section below adapts the panel handling of Beads (beads/beads.cc,
// beads/cv_reader.cc, beads/ui.cc at eurorack@f4cfa769) and keeps its notice:
//
//   Copyright 2017-2021 Emilie Gillet.
//   Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//   Author: Frédéric Meslin (fred@fredslab.net)
//   Author: Oliver Rockstedt (info@sourcebox.de)
//
//   Permission is hereby granted, free of charge, to any person obtaining a copy
//   of this software and associated documentation files (the "Software"), to deal
//   in the Software without restriction, including without limitation the rights
//   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
//   copies of the Software, and to permit persons to whom the Software is
//   furnished to do so, subject to the following conditions:
//
//   The above copyright notice and this permission notice shall be included in
//   all copies or substantial portions of the Software.
//
//   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
//   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
//   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
//   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
//   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
//   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
//   THE SOFTWARE.

#include "engine.h"

#include <algorithm>
#include <cmath>

namespace fracture {

namespace {
constexpr int kChunk = 256;              // host frames per push/pull round
constexpr double kConfigFadeSeconds = 0.005;
constexpr double kBypassFadeSeconds = 0.010;
constexpr double kGainRampSeconds = 0.050;  // calibration and output trim
const int kNativeRates[3] = {48000, 32000, 24000};
}  // namespace

// --- Controls ---------------------------------------------------------------

Controls::Controls() {
  // beads/cv_reader.cc: every pot 0.05 one-pole; TIME 0.001 hysteresis.
  density_.Init(PotLaw::kNormal, 0.05f, 0.0f);
  time_.Init(PotLaw::kNormal, 0.05f, 0.001f);
  size_.Init(PotLaw::kNormal, 0.05f, 0.0f);
  shape_.Init(PotLaw::kNormal, 0.05f, 0.0f);
  pitch_.Init(PotLaw::kDetune, 0.05f, 0.0f);
  time_amount_.Init(PotLaw::kAttenuverter, 0.05f, 0.0f);
  size_amount_.Init(PotLaw::kAttenuverter, 0.05f, 0.0f);
  shape_amount_.Init(PotLaw::kAttenuverter, 0.05f, 0.0f);
  pitch_amount_.Init(PotLaw::kAttenuverter, 0.05f, 0.0f);
  feedback_.Init(PotLaw::kNormal, 0.05f, 0.0f);
  dry_wet_.Init(PotLaw::kNormal, 0.05f, 0.0f);
  reverb_.Init(PotLaw::kNormal, 0.05f, 0.0f);
}

void Controls::Snap(const PotPositions& p) {
  density_.Snap(p.density); time_.Snap(p.time); size_.Snap(p.size);
  shape_.Snap(p.shape); pitch_.Snap(p.pitch);
  time_amount_.Snap(p.time_random); size_amount_.Snap(p.size_random);
  shape_amount_.Snap(p.shape_random); pitch_amount_.Snap(p.pitch_random);
  feedback_.Snap(p.feedback); dry_wet_.Snap(p.mix); reverb_.Snap(p.reverb);
}

void Controls::Update(const PotPositions& p) {
  density_.Process(p.density); time_.Process(p.time); size_.Process(p.size);
  shape_.Process(p.shape); pitch_.Process(p.pitch);
  time_amount_.Process(p.time_random); size_amount_.Process(p.size_random);
  shape_amount_.Process(p.shape_random); pitch_amount_.Process(p.pitch_random);
  feedback_.Process(p.feedback); dry_wet_.Process(p.mix); reverb_.Process(p.reverb);
}

void Controls::Fill(const EngineSettings& s, NativeControls* c) const {
  // beads/beads.cc Process(), with every CV input unpatched.
  auto randomized = [](beads::RandomizedParameter* r, float base, float amount) {
    r->base = base;
    r->attenuverter = amount;
    r->cv = 0.0f;
    r->has_cv = false;
  };
  randomized(&c->parameters.time, time_.value(), time_amount_.value());
  randomized(&c->parameters.size, size_.value(), size_amount_.value());
  randomized(&c->parameters.shape, shape_.value(), shape_amount_.value());
  randomized(&c->parameters.pitch, pitch_.value(), pitch_amount_.value());
  c->parameters.monophonic_mode = false;

  c->density.base = density_.value();
  c->density.cv = 0.0f;

  // Mix pots: pot * 1.005, clamped. The assignable-CV term is absent (no CV).
  auto mix = [](float v) { return std::min(std::max(v * 1.005f, 0.0f), 1.0f); };
  c->mix.feedback = mix(feedback_.value());
  c->mix.dry_wet = mix(dry_wet_.value());
  c->mix.reverb_amount = mix(reverb_.value());
  c->mix.output_gate = false;

  // ui.cc: SEED pressed -> ON; otherwise LOCKED (continuous) or OFF (gated).
  c->seed_button = s.seed_pressed ? beads::SEED_BUTTON_STATE_ON
                   : (s.seed_gated ? beads::SEED_BUTTON_STATE_OFF
                                   : beads::SEED_BUTTON_STATE_LOCKED);
  c->freeze = s.freeze;
}

// --- Engine -----------------------------------------------------------------

bool Engine::Fifo::Push(beads::FloatFrame f) {
  if (size == data.size()) return false;
  data[(read + size) % data.size()] = f;
  ++size;
  return true;
}

bool Engine::Fifo::Pop(beads::FloatFrame* f) {
  if (size == 0) return false;
  *f = data[read];
  read = (read + 1) % data.size();
  --size;
  return true;
}

void GainRamp::Prepare(double rate, double seconds) {
  length_ = std::max(1, static_cast<int>(std::lround(rate * seconds)));
}

void GainRamp::Snap(float g) {
  value_ = target_ = g;
  remaining_ = 0;
}

void GainRamp::Start(float target) {
  target_ = target;
  remaining_ = length_;
  ratio_ = std::pow(static_cast<double>(target) / value_, 1.0 / length_);
}

Engine::Engine(uint32_t seed, uint8_t fill) : core_(seed, fill) {}

int Engine::RateIndex(Quality q) {
  const int rate = NativeRate(q);
  return rate == 48000 ? 0 : (rate == 32000 ? 1 : 2);
}

void Engine::Prepare(double host_rate, const EngineSettings& s, bool mono) {
  host_rate_ = host_rate;
  latency_ = 0;
  for (int i = 0; i < 3; ++i) {
    Bridge& b = bridges_[i];
    const double native = kNativeRates[i];
    // The quantum of the slowest quality using this rate (all equal per rate).
    const int quantum = kNativeRates[i] / 4000;
    b.direct = std::fabs(host_rate - native) < 1e-6;
    if (b.direct) {
      b.min_latency = quantum;
    } else {
      b.to_native.Prepare(host_rate, native);
      b.to_host.Prepare(native, host_rate);
      // Host frames produced lag host frames consumed by at most this much:
      // to_native look-ahead + a pending quantum + to_host look-ahead (+margin).
      const double ratio = host_rate / native;
      b.min_latency = static_cast<int>(std::ceil(
          b.to_native.half_width() +
          (quantum + b.to_host.half_width() + 2) * ratio)) + 4;
    }
    latency_ = std::max(latency_, b.min_latency);
  }

  const size_t burst = static_cast<size_t>(
      std::ceil((kMaxQuantum + 2) * std::max(1.0, host_rate / 24000.0)));
  native_in_.Allocate(kMaxQuantum + 4 * static_cast<size_t>(
      std::ceil(48000.0 / std::min(host_rate, 48000.0))) + 64);
  host_out_.Allocate(static_cast<size_t>(latency_) + kChunk + 2 * burst + 64);
  dry_delay_.assign(static_cast<size_t>(latency_), beads::FloatFrame());
  dry_write_ = 0;

  config_step_ = static_cast<float>(1.0 / (kConfigFadeSeconds * host_rate));
  bypass_step_ = static_cast<float>(1.0 / (kBypassFadeSeconds * host_rate));
  config_gain_ = 1.0f;
  bypass_gain_ = s.bypass ? 1.0f : 0.0f;
  in_gain_.Prepare(host_rate, kGainRampSeconds);
  out_gain_.Prepare(host_rate, kGainRampSeconds);
  in_gain_.Snap(s.input_gain);
  out_gain_.Snap(s.output_gain);
  input_peak_ = 0.0f;
  pending_ = false;
  fifo_errors_ = 0;
  controls_.Snap(s.pots);
  core_.Reset();  // a second prepare renders as the first
  ApplyConfig(s.quality, mono, true);
  input_.Snap(s.auto_gain);
}

void Engine::ApplyConfig(Quality q, bool mono, bool reset_gain) {
  mono_ = mono;
  input_.Configure(q, reset_gain);
  core_.Configure(q, mono);
  bridge_ = &bridges_[RateIndex(q)];
  bridge_->to_native.Reset();
  bridge_->to_host.Reset();
  native_in_.Clear();
  host_out_.Clear();
  beads::FloatFrame zero;
  zero.l = zero.r = 0.0f;
  for (int i = 0; i < latency_; ++i) host_out_.Push(zero);  // constant latency
}

void Engine::RunQuanta(const EngineSettings& s) {
  const size_t quantum = static_cast<size_t>(Quantum(core_.quality()));
  beads::FloatFrame in[kMaxQuantum], conditioned[kMaxQuantum], out[kMaxQuantum];
  NativeControls controls;
  while (native_in_.size >= quantum) {
    for (size_t i = 0; i < quantum; ++i) native_in_.Pop(&in[i]);
    controls_.Update(s.pots);
    controls_.Fill(s, &controls);
    input_.Process(s.auto_gain, in, conditioned, quantum);
    core_.Process(controls, conditioned, out, quantum);
    for (size_t i = 0; i < quantum; ++i) {
      if (bridge_->direct) {
        if (!host_out_.Push(out[i])) ++fifo_errors_;
      } else {
        bridge_->to_host.Push(out[i], [this](beads::FloatFrame f) {
          if (!host_out_.Push(f)) ++fifo_errors_;
        });
      }
    }
  }
}

void Engine::Process(const float* in_l, const float* in_r, float* out_l,
                     float* out_r, int n, const EngineSettings& s) {
  const bool mono = in_r == nullptr;
  float peak = 0.0f;
  for (int start = 0; start < n; start += kChunk) {
    const int count = std::min(kChunk, n - start);

    // Configuration changes (quality, input layout) wait for Freeze to be off,
    // because Configure() clears the recorded buffer, and happen faded out.
    const bool wanted = s.quality != core_.quality() || mono != mono_;
    pending_ = wanted;
    if (wanted && !s.freeze && config_gain_ <= 0.0f) {
      ApplyConfig(s.quality, mono, mono != mono_);  // as the firmware's codec restart
      pending_ = false;
    }
    const bool fade_out = pending_ && !s.freeze;

    for (int i = start; i < start + count; ++i) {
      beads::FloatFrame f;
      const float g = in_gain_.Next(s.input_gain);  // 1: the sample unchanged
      f.l = g * in_l[i];
      f.r = g * (mono ? in_l[i] : in_r[i]);  // mono: as the hardware's normalization
      peak = std::max(peak, std::max(std::fabs(f.l), std::fabs(f.r)));
      if (bridge_->direct) {
        if (!native_in_.Push(f)) ++fifo_errors_;
      } else {
        bridge_->to_native.Push(f, [this](beads::FloatFrame g) {
          if (!native_in_.Push(g)) ++fifo_errors_;
        });
      }
      RunQuanta(s);
    }

    for (int i = start; i < start + count; ++i) {
      beads::FloatFrame wet;
      if (!host_out_.Pop(&wet)) {
        wet.l = wet.r = 0.0f;
        ++fifo_errors_;
      }
      // Dry signal delayed by the reported latency, for an aligned bypass.
      beads::FloatFrame dry = dry_delay_[dry_write_];
      dry_delay_[dry_write_].l = in_l[i];
      dry_delay_[dry_write_].r = mono ? in_l[i] : in_r[i];
      dry_write_ = (dry_write_ + 1) % dry_delay_.size();

      config_gain_ = fade_out ? std::max(0.0f, config_gain_ - config_step_)
                              : std::min(1.0f, config_gain_ + config_step_);
      bypass_gain_ = s.bypass ? std::min(1.0f, bypass_gain_ + bypass_step_)
                              : std::max(0.0f, bypass_gain_ - bypass_step_);
      // The output gain folds into w: at 1 the products below are unchanged.
      const float w = config_gain_ * (1.0f - bypass_gain_) *
                      out_gain_.Next(s.output_gain);
      out_l[i] = w * wet.l + bypass_gain_ * dry.l;
      out_r[i] = w * wet.r + bypass_gain_ * dry.r;
    }
  }
  input_peak_ = peak;
}

}  // namespace fracture
