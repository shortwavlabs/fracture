// SPDX-License-Identifier: MIT
// Copyright 2026 Shortwav Labs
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
