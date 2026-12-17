// SPDX-License-Identifier: AGPL-3.0-only AND MIT
// FRACTURE adaptations: Copyright 2026 Shortwav Labs (AGPL-3.0-only, LICENSE). The upstream notice below
// is kept unchanged and covers the adapted upstream code (MIT).
// Copyright 2017 Emilie Gillet.
//
// Author: Emilie Gillet (emilie.o.gillet@gmail.com)
//
// Permission is hereby granted, free of charge, to any person obtaining a copy
// of this software and associated documentation files (the "Software"), to deal
// in the Software without restriction, including without limitation the rights
// to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
// copies of the Software, and to permit persons to whom the Software is
// furnished to do so, subject to the following conditions:
//
// The above copyright notice and this permission notice shall be included in
// all copies or substantial portions of the Software.
//
// THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
// IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
// FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
// AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
// LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
// OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN
// THE SOFTWARE.
//
// See http://creativecommons.org/licenses/MIT/ for more information.
//
// -----------------------------------------------------------------------------
//
// Panel pot laws of Beads, transcribed for FRACTURE (Shortwav Labs, 2026-12-13).
//
// Sources, eurorack@f4cfa7697095a28d292bff758beb51deb49b5a86:
//   beads/cv_reader.h  PotChannel::Process (laws, 0.05 one-pole)
//   beads/cv_reader.cc CvReader::Init (law per pot, 0.001 hysteresis on TIME)
//   stmlib/dsp/hysteresis_filter.h (hysteresis)
//   beads/beads.cc     Process() (pot -> Parameters, mix pot * 1.005, clamp)
// cv_reader.h cannot be compiled here because it includes hardware drivers, so
// the arithmetic is copied verbatim. Changes, all FRACTURE's:
//   - Input is a pot position in [0, 1] instead of a 16-bit ADC code.
//   - Snap() initializes the smoother to the current position (the hardware
//     boots from 0 and glides), so a restored plug-in does not glide.
// See docs/UPSTREAM-MODIFICATIONS.md.

#ifndef FRACTURE_ENGINE_POT_LAWS_H_
#define FRACTURE_ENGINE_POT_LAWS_H_

#include <algorithm>
#include <cmath>

#include "stmlib/dsp/dsp.h"

namespace fracture {

enum class PotLaw { kNormal, kAttenuverter, kDetune };

// Position in [0, 1] -> law output, as PotChannel::Process does before smoothing.
inline float ApplyPotLaw(PotLaw law, float position) {
  // The ADC code is 0..65535, so the hardware never sees exactly 1.0.
  float v = std::min(std::max(position, 0.0f), 65535.0f / 65536.0f);
  if (law == PotLaw::kAttenuverter) {
    v -= 0.5f;
    v = (2.0f / 0.47f) * v * std::max(fabsf(v) - 0.03f, 0.0f);
  } else if (law == PotLaw::kDetune) {
    float detune = 2.0f * v - 1.0f;
    float sign = detune < 0.0f ? -1.0f : 1.0f;
    detune = detune * sign * 6.0f;
    MAKE_INTEGRAL_FRACTIONAL(detune);
    const float intervals[8] = {
      0.0f, 1.0f, 3.0f, 4.0f, 7.0f, 12.0f, 24.0f, 24.0f
    };
    detune_fractional = std::max(
        (detune_fractional - 0.33333333f) * 1.5f, 0.0f);
    float a = intervals[detune_integral];
    float b = intervals[detune_integral + 1];
    v = stmlib::Crossfade(a, b, stmlib::SmoothStep(detune_fractional)) * sign;
  }
  return v;
}

// One panel pot: law, one-pole smoothing and hysteresis, run once per 4 kHz
// control block (the hardware block rate in every quality mode).
class PotChannel {
 public:
  void Init(PotLaw law, float lp_coefficient, float hysteresis) {
    law_ = law;
    lp_coefficient_ = lp_coefficient;
    hysteresis_ = hysteresis;
    lp_ = 0.0f;
    value_ = 0.0f;
  }

  void Snap(float position) {
    lp_ = value_ = ApplyPotLaw(law_, position);
  }

  void Process(float position) {
    ONE_POLE(lp_, ApplyPotLaw(law_, position), lp_coefficient_);
    if (hysteresis_ == 0.0f) {
      value_ = lp_;
    } else {
      float error = lp_ - value_;
      if (error > hysteresis_) {
        value_ = lp_ - hysteresis_;
      } else if (error < -hysteresis_) {
        value_ = lp_ + hysteresis_;
      }
    }
  }

  float value() const { return value_; }

 private:
  PotLaw law_ = PotLaw::kNormal;
  float lp_coefficient_ = 0.05f;
  float hysteresis_ = 0.0f;
  float lp_ = 0.0f;
  float value_ = 0.0f;
};

}  // namespace fracture

#endif  // FRACTURE_ENGINE_POT_LAWS_H_
