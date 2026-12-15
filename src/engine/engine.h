// FRACTURE — host-rate engine around BeadsCore. No JUCE.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// Host audio -> (resample to the quality's native rate) -> fixed firmware
// quantum -> BeadsCore -> (resample back) -> host. Constant latency for a given
// host rate, whatever the quality. Allocates in Prepare() only.

#ifndef FRACTURE_ENGINE_ENGINE_H_
#define FRACTURE_ENGINE_ENGINE_H_

#include <cstdint>
#include <memory>
#include <vector>

#include "beads_core.h"
#include "input_stage.h"
#include "pot_laws.h"
#include "resampler.h"

namespace fracture {

// What the host is told the tail lasts (getTailLengthSeconds): the longest
// decaying tail measured, 37.3 s (feedback and reverb at maximum, Dirty Tape
// without its input soft clip). Delay mode at high feedback and Freeze sound
// longer, and since P1B Dirty Tape does not fall silent. See TestTail.
constexpr double kTailSeconds = 40.0;

// Raw panel positions in [0, 1]; 0.5 is the center of every pot.
struct PotPositions {
  float density = 0.5f, time = 0.5f, size = 0.5f, shape = 0.5f, pitch = 0.5f;
  float time_random = 0.5f, size_random = 0.5f, shape_random = 0.5f,
        pitch_random = 0.5f;
  float feedback = 0.0f, mix = 0.5f, reverb = 0.0f;
};

struct EngineSettings {
  PotPositions pots;
  bool freeze = false;
  bool seed_pressed = false;  // momentary SEED button
  bool seed_gated = false;    // false: continuous (upstream "locked")
  Quality quality = Quality::kDigital;
  bool bypass = false;
  bool auto_gain = false;  // AUTO GAIN: the firmware's automatic input gain
  // P3, host-rate gains, both exactly 1 by default (no change to the signal).
  // input_gain: interface calibration, applied before the rate bridge and the
  // input stage. output_gain: on the wet term only (output trim / input_gain);
  // the bypass path stays the raw input. Both > 0; ramped over kGainRampSeconds.
  float input_gain = 1.0f;
  float output_gain = 1.0f;
};

// A multiplicative ramp to a positive target over a fixed time; exact at rest.
class GainRamp {
 public:
  void Prepare(double rate, double seconds);
  void Snap(float g);
  float Next(float target) {
    if (target != target_) Start(target);
    if (remaining_ > 0) value_ = --remaining_ == 0 ? target_ : value_ * ratio_;
    return static_cast<float>(value_);
  }

 private:
  void Start(float target);
  double value_ = 1.0, ratio_ = 1.0;
  float target_ = 1.0f;
  int length_ = 1, remaining_ = 0;
};

// Panel pots -> beads::Processor arguments, once per 4 kHz control block.
class Controls {
 public:
  Controls();
  void Snap(const PotPositions& p);
  void Update(const PotPositions& p);
  void Fill(const EngineSettings& s, NativeControls* out) const;

 private:
  PotChannel density_, time_, size_, shape_, pitch_;
  PotChannel time_amount_, size_amount_, shape_amount_, pitch_amount_;
  PotChannel feedback_, dry_wet_, reverb_;
};

class Engine {
 public:
  explicit Engine(uint32_t seed = BeadsCore::kUpstreamSeed, uint8_t fill = 0);

  // Allocates. Applies |s|.quality and |mono| immediately.
  void Prepare(double host_rate, const EngineSettings& s, bool mono);
  int latency() const { return latency_; }  // host samples, every quality

  // Real-time safe. |in_r| may be null (mono input). Any |n| >= 0.
  void Process(const float* in_l, const float* in_r, float* out_l, float* out_r,
               int n, const EngineSettings& s);

  Quality active_quality() const { return core_.quality(); }
  // A quality or input-layout change waits while Freeze is on.
  bool config_pending() const { return pending_; }
  uint64_t fifo_errors() const { return fifo_errors_; }  // should stay 0
  // Peak |input x input_gain| over both channels during the last Process().
  float input_peak() const { return input_peak_; }

 private:
  struct Fifo {
    std::vector<beads::FloatFrame> data;
    size_t read = 0, size = 0;
    void Allocate(size_t capacity) { data.assign(capacity, beads::FloatFrame()); }
    void Clear() { read = size = 0; }
    bool Push(beads::FloatFrame f);
    bool Pop(beads::FloatFrame* f);
  };
  struct Bridge {  // host rate <-> one native rate
    bool direct = true;
    Resampler to_native, to_host;
    int min_latency = 0;
  };

  static int RateIndex(Quality q);  // 48k, 32k, 24k
  void ApplyConfig(Quality q, bool mono, bool reset_gain);
  void RunQuanta(const EngineSettings& s);

  InputStage input_;
  BeadsCore core_;
  Controls controls_;
  Bridge bridges_[3];
  Bridge* bridge_ = &bridges_[0];
  Fifo native_in_, host_out_;
  std::vector<beads::FloatFrame> dry_delay_;  // exactly latency_ frames
  size_t dry_write_ = 0;

  double host_rate_ = 48000.0;
  int latency_ = kMaxQuantum;
  bool mono_ = false;
  bool pending_ = false;
  float config_gain_ = 1.0f, config_step_ = 0.0f;
  float bypass_gain_ = 0.0f, bypass_step_ = 0.0f;
  GainRamp in_gain_, out_gain_;
  float input_peak_ = 0.0f;
  uint64_t fifo_errors_ = 0;
};

}  // namespace fracture

#endif  // FRACTURE_ENGINE_ENGINE_H_
