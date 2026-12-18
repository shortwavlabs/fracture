// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// FRACTURE test shim: the one type beads/gain_control.h needs from the hardware
// codec driver (beads/drivers/codec.h, not vendored), so the pristine gain
// control compiles for the equivalence test. Layout as upstream: two int32.
#ifndef BEADS_DRIVERS_CODEC_H_
#define BEADS_DRIVERS_CODEC_H_

#include <stdint.h>

namespace beads {
class Codec {
 public:
  struct Frame {
    int32_t l;
    int32_t r;
  };
};
}  // namespace beads

#endif  // BEADS_DRIVERS_CODEC_H_
