// FRACTURE — streaming stereo windowed-sinc resampler.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// Push one input frame, receive zero or more output frames. Output k is the
// band-limited input evaluated at input time k * in_rate / out_rate, so the
// resampler adds no time offset; it only emits an output once the W input
// frames after it have arrived. Kaiser-windowed sinc, cutoff at 90% of the
// lower Nyquist frequency, 16 zero crossings per side. Allocates in Prepare()
// only.

#ifndef FRACTURE_ENGINE_RESAMPLER_H_
#define FRACTURE_ENGINE_RESAMPLER_H_

#include <cmath>
#include <cstdint>
#include <vector>

#include "beads/dsp/frame.h"

namespace fracture {

class Resampler {
 public:
  void Prepare(double in_rate, double out_rate) {
    step_ = in_rate / out_rate;
    const double fc = 0.9 * std::fmin(1.0, out_rate / in_rate);  // x input Nyquist
    half_width_ = static_cast<int>(std::ceil(kZeroCrossings / fc));
    table_.assign(static_cast<size_t>(half_width_ * kTableResolution + 2), 0.0f);
    const double i0_beta = BesselI0(kBeta);
    for (size_t i = 0; i + 1 < table_.size(); ++i) {
      const double x = static_cast<double>(i) / kTableResolution;  // input samples
      const double r = x / half_width_;
      if (r >= 1.0) break;
      const double u = M_PI * fc * x;
      const double sinc = x == 0.0 ? 1.0 : std::sin(u) / u;
      const double w = BesselI0(kBeta * std::sqrt(1.0 - r * r)) / i0_beta;
      table_[i] = static_cast<float>(fc * sinc * w);
    }
    history_.assign(static_cast<size_t>(4 * half_width_ + 8), beads::FloatFrame());
    Reset();
  }

  void Reset() {
    for (auto& f : history_) f.l = f.r = 0.0f;
    write_ = 0;
    newest_ = -1;
    base_ = 0;
    frac_ = 0.0;
  }

  // Input frames an output waits for (its look-ahead), in input samples.
  int half_width() const { return half_width_; }

  template <typename Sink>
  void Push(beads::FloatFrame in, Sink&& sink) {
    // Mirrored ring: every frame is stored twice so a window never wraps.
    const size_t half = history_.size() / 2;
    history_[write_] = history_[write_ + half] = in;
    write_ = (write_ + 1) % half;
    ++newest_;
    while (base_ + half_width_ <= newest_) {
      sink(Evaluate(half));
      frac_ += step_;
      const double whole = std::floor(frac_);
      base_ += static_cast<int64_t>(whole);
      frac_ -= whole;
    }
  }

 private:
  static constexpr int kZeroCrossings = 16;
  static constexpr int kTableResolution = 256;
  static constexpr double kBeta = 8.0;  // about 80 dB stopband

  static double BesselI0(double x) {
    double sum = 1.0, term = 1.0;
    for (int k = 1; k < 64 && term > 1e-12 * sum; ++k) {
      term *= (x / (2.0 * k)) * (x / (2.0 * k));
      sum += term;
    }
    return sum;
  }

  float Kernel(double distance) const {
    const double pos = std::fabs(distance) * kTableResolution;
    const size_t i = static_cast<size_t>(pos);
    if (i + 1 >= table_.size()) return 0.0f;
    const float t = static_cast<float>(pos - static_cast<double>(i));
    return table_[i] + (table_[i + 1] - table_[i]) * t;
  }

  // Output at input time base_ + frac_, from frames base_-W+1 .. base_+W.
  beads::FloatFrame Evaluate(size_t half) const {
    // Ring index of frame base_ - W + 1; newest_ sits at write_ - 1.
    const int64_t first = base_ - half_width_ + 1;
    const int64_t back = newest_ - first;  // frames from first to newest
    size_t idx = (write_ + half - 1 + half - static_cast<size_t>(back % half)) % half;
    beads::FloatFrame acc;
    acc.l = acc.r = 0.0f;
    for (int j = -half_width_ + 1; j <= half_width_; ++j, ++idx) {
      const float h = Kernel(frac_ - j);
      acc.l += h * history_[idx].l;
      acc.r += h * history_[idx].r;
    }
    return acc;
  }

  double step_ = 1.0;
  int half_width_ = 1;
  std::vector<float> table_;
  std::vector<beads::FloatFrame> history_;
  size_t write_ = 0;
  int64_t newest_ = -1;  // index of the newest input frame
  int64_t base_ = 0;     // floor of the next output's input time
  double frac_ = 0.0;
};

}  // namespace fracture

#endif  // FRACTURE_ENGINE_RESAMPLER_H_
