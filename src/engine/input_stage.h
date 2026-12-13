// FRACTURE — input conditioning: the Beads firmware's gain control.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// Mirrors beads/beads.cc: beads::GainControl turns codec input into the
// processor's input, at the medium's native rate, once per quantum.
//   AUTO GAIN on:  the firmware's automatic gain (setting 0), no clipping.
//   AUTO GAIN off: the firmware's manual gain at its lowest setting, which is
//                  exactly unity, followed by the medium's limiting: hard clip
//                  (Digital, Vintage Digital), dynamic soft clip (Clean Tape),
//                  soft clip (Dirty Tape).
// Both paths always run; a toggle crossfades between them over 50 ms (the
// firmware switches within one 0.25 ms block). Turning AUTO GAIN on restarts
// the gain learning, as the firmware's long press does.

#ifndef FRACTURE_ENGINE_INPUT_STAGE_H_
#define FRACTURE_ENGINE_INPUT_STAGE_H_

#include <cstddef>

#include "beads/gain_control.h"
#include "beads_core.h"

namespace fracture {

class InputStage {
 public:
  static constexpr float kToggleSeconds = 0.05f;

  // |reset| as the firmware's ConfigureAndStartCodec(): true at start-up and
  // when the input layout changes, false for a change of medium.
  void Configure(Quality quality, bool reset);
  // Jumps to |auto_gain| without a crossfade (after Configure at start-up).
  void Snap(bool auto_gain);

  // Real-time safe. |size| is the quantum of the configured quality.
  void Process(bool auto_gain, const beads::FloatFrame* in,
               beads::FloatFrame* out, size_t size);

 private:
  beads::GainControl automatic_, manual_;
  float mix_ = 0.0f;   // 0: manual path, 1: automatic path
  float step_ = 0.0f;  // per native sample
  bool auto_gain_ = false;
};

}  // namespace fracture

#endif  // FRACTURE_ENGINE_INPUT_STAGE_H_
