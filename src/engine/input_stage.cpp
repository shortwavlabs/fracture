// FRACTURE — input conditioning (see input_stage.h).
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// The soft-clipping choice per medium is beads/beads.cc
// ConfigureAndStartCodec(), Copyright 2014-2021 Emilie Gillet, MIT license.

#include "input_stage.h"

#include <algorithm>

namespace fracture {

namespace {

// beads/settings.h: gain 0 selects automatic gain; 1..255 are manual settings.
constexpr uint8_t kAutoGainSetting = 0;
// The lowest manual setting: 1 + 39 * (1/255)^4 rounds to exactly 1.0f.
constexpr uint8_t kUnityGainSetting = 1;

beads::GainControl::SoftClippingMode SoftClipping(Quality q) {
  switch (q) {
    case Quality::kDirtyTape: return beads::GainControl::SOFT_CLIPPING_MODE_ON;
    case Quality::kCleanTape: return beads::GainControl::SOFT_CLIPPING_MODE_DYNAMIC;
    default:                  return beads::GainControl::SOFT_CLIPPING_MODE_OFF;
  }
}

}  // namespace

void InputStage::Configure(Quality quality, bool reset) {
  const float rate = static_cast<float>(NativeRate(quality));
  automatic_.Init(rate, SoftClipping(quality), reset);
  manual_.Init(rate, SoftClipping(quality), reset);
  step_ = 1.0f / (kToggleSeconds * rate);
}

void InputStage::Snap(bool auto_gain) {
  auto_gain_ = auto_gain;
  mix_ = auto_gain ? 1.0f : 0.0f;
}

void InputStage::Process(bool auto_gain, const beads::FloatFrame* in,
                         beads::FloatFrame* out, size_t size) {
  if (auto_gain && !auto_gain_) automatic_.Restart();
  auto_gain_ = auto_gain;

  // The firmware's arguments, with the engine having already copied a mono
  // input to both channels (its normalization) and no codec restart blanking.
  beads::FloatFrame from_automatic[kMaxQuantum];
  automatic_.Process(true, kAutoGainSetting, false, false, in, from_automatic, size);
  manual_.Process(true, kUnityGainSetting, false, false, in, out, size);

  const float target = auto_gain ? 1.0f : 0.0f;
  if (mix_ == 0.0f && target == 0.0f) return;  // manual path, untouched
  for (size_t i = 0; i < size; ++i) {
    mix_ = target > mix_ ? std::min(target, mix_ + step_) : std::max(target, mix_ - step_);
    if (mix_ == 1.0f) {
      out[i] = from_automatic[i];
    } else if (mix_ != 0.0f) {
      out[i].l += (from_automatic[i].l - out[i].l) * mix_;
      out[i].r += (from_automatic[i].r - out[i].r) * mix_;
    }
  }
}

}  // namespace fracture
