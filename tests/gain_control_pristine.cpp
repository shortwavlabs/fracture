// FRACTURE — the unmodified upstream gain control, for the equivalence test.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// Compiles third_party/eurorack/beads/gain_control.cc byte for byte, renamed
// into namespace beads_pristine so it can sit next to the overlay version, and
// with private members opened so the test can give both the same start state.
// Its own library: the overlay include directory must not be visible here.

#include <inttypes.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include <algorithm>
#include <cmath>

#include "gain_control_pristine.h"

#define private public
#define beads beads_pristine
#include "beads/gain_control.cc"
#undef beads
#undef private

namespace pristine_gain {

struct Impl {
  beads_pristine::GainControl gc;
};

Pristine::Pristine() : impl_(new Impl()) {}
Pristine::~Pristine() { delete impl_; }

void Pristine::Init(float sample_rate, int soft_clipping_mode, bool reset) {
  impl_->gc.Init(sample_rate,
                 static_cast<beads_pristine::GainControl::SoftClippingMode>(soft_clipping_mode),
                 reset);
}

void Pristine::SetManualGain(float g) { impl_->gc.manual_gain_ = g; }
void Pristine::Restart() { impl_->gc.Restart(); }

void Pristine::Process(uint8_t gain, const float* l, const float* r, float* out_l,
                       float* out_r, size_t size) {
  beads_pristine::Codec::Frame in[64];
  beads_pristine::FloatFrame out[64];
  for (size_t i = 0; i < size; ++i) {
    in[i].l = static_cast<int32_t>(static_cast<double>(l[i]) * 2147483648.0);
    in[i].r = static_cast<int32_t>(static_cast<double>(r[i]) * 2147483648.0);
  }
  impl_->gc.Process(true, gain, false, false, in, out, size);
  for (size_t i = 0; i < size; ++i) {
    out_l[i] = out[i].l;
    out_r[i] = out[i].r;
  }
}

}  // namespace pristine_gain
