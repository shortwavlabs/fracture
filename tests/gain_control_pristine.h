// FRACTURE — wrapper around the unmodified upstream gain control (tests only).
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
#ifndef FRACTURE_TESTS_GAIN_CONTROL_PRISTINE_H_
#define FRACTURE_TESTS_GAIN_CONTROL_PRISTINE_H_

#include <stddef.h>
#include <stdint.h>

namespace pristine_gain {

struct Impl;

class Pristine {
 public:
  Pristine();
  ~Pristine();
  void Init(float sample_rate, int soft_clipping_mode, bool reset);
  void SetManualGain(float g);  // the overlay's start state (its note 3)
  void Restart();
  // Inputs must be exactly representable as int32 / 2^31 (the codec format),
  // and size <= 64.
  void Process(uint8_t gain, const float* l, const float* r, float* out_l, float* out_r,
               size_t size);

 private:
  Impl* impl_;
};

}  // namespace pristine_gain

#endif  // FRACTURE_TESTS_GAIN_CONTROL_PRISTINE_H_
