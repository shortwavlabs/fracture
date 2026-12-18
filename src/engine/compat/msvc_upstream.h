// SPDX-License-Identifier: AGPL-3.0-only
// Copyright 2026 Shortwav Labs
// FRACTURE: force-included by MSVC builds of code that includes upstream Beads
// and stmlib headers (CMakeLists.txt). The only GNU construct left in those
// headers after the overlay is __attribute__((always_inline)) in
// stmlib/utils/dsp.h, an optimisation hint with no effect on results.
#pragma once
#if defined(_MSC_VER) && !defined(__clang__)
#define __attribute__(x)
#endif
