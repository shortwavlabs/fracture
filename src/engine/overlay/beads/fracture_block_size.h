// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// FRACTURE (Shortwav Labs, 2026-12-13): the fixed size that replaces upstream's
// variable-length arrays, which MSVC does not accept. 24 frames is the
// firmware's kMaxCodecBlockSize (beads/drivers/codec.h); FRACTURE passes at
// most 12 (48 kHz / 4000). Used only by the overlay copies of upstream files;
// see docs/UPSTREAM-MODIFICATIONS.md.
#ifndef BEADS_FRACTURE_BLOCK_SIZE_H_
#define BEADS_FRACTURE_BLOCK_SIZE_H_

#include <cstddef>

namespace beads {
const size_t kFractureMaxBlockSize = 24;
}  // namespace beads

#endif  // BEADS_FRACTURE_BLOCK_SIZE_H_
