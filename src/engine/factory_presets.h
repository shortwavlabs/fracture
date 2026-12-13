// FRACTURE — factory presets: one table, shared by the plug-in, its tests and any
// future editor. Plain data, no JUCE.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// Values are raw panel positions in [0, 1], as the parameters store them; the
// engine applies the upstream pot laws. A preset sets every pot, Quality and
// Seed Mode. Recalling one also releases Freeze and Seed and turns AUTO GAIN and
// Bypass off; nothing else is touched. Provisional until the owner's audition:
// see docs/PRESETS.md. The ids are stable: never reuse or rename one.

#pragma once

#include <array>

#include "engine.h"

namespace fracture {

struct FactoryPreset {
  const char* id;    // stable identifier
  const char* name;  // shown to the user
  Quality quality;
  bool seed_gated;   // Seed Mode: false continuous, true gated
  PotPositions pots;
};

// PotPositions order: density, time, size, shape, pitch,
//                     time_random, size_random, shape_random, pitch_random,
//                     feedback, mix, reverb.
inline constexpr std::array<FactoryPreset, 10> kFactoryPresets = {{
    // The approved P0 default sound: exactly the parameter defaults.
    {"fracture", "Fracture", Quality::kDigital, false,
     {0.90f, 0.20f, 0.55f, 0.40f, 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.30f, 0.60f, 0.30f}},
    // Delay mode (Size 100 %). In delay mode Density sets the delay: the further
    // from its centre, the shorter. Right of centre it adds a second tap at 0.77
    // of the first, its gain slowly modulated. Here: repeats near 320 and 420 ms;
    // Time Random wobbles the delay time.
    {"tape-echo", "Tape Echo", Quality::kCleanTape, false,
     {0.82f, 0.00f, 1.00f, 0.00f, 0.50f, 0.62f, 0.50f, 0.50f, 0.50f, 0.35f, 0.12f, 0.20f}},
    // Density at its centre makes no grains: the dry signal and the reverb only.
    {"afterglow", "Afterglow", Quality::kDigital, false,
     {0.50f, 0.20f, 0.55f, 0.40f, 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.00f, 0.00f, 0.85f}},
    // Grains an octave up (Pitch 0.93 = +12 st), fed back: rising octaves.
    {"celestial", "Celestial", Quality::kDigital, false,
     {0.82f, 0.25f, 0.70f, 0.70f, 0.93f, 0.50f, 0.50f, 0.50f, 0.50f, 0.45f, 0.50f, 0.70f}},
    // Regular, long, overlapping grains an octave down (Pitch 0.07 = -12 st),
    // read from slightly varying places, as in Suspension.
    {"displacement", "Displacement", Quality::kDigital, false,
     {0.25f, 0.05f, 0.70f, 0.65f, 0.07f, 0.65f, 0.50f, 0.50f, 0.50f, 0.00f, 0.70f, 0.15f}},
    // Delay mode, repeats about every 200 ms, Shape gating each repeat. Freeze
    // loops the current slice; tapping Seed sets the tempo. Feedback stays well
    // under the point (0.30-0.40 here) where the loop starts to run away.
    {"stutter", "Stutter", Quality::kVintageDigital, false,
     {0.15f, 0.00f, 1.00f, 0.65f, 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.25f, 0.22f, 0.10f}},
    // About seven random grains a second, from random places in the buffer, of
    // random lengths.
    {"shatter", "Shatter", Quality::kDirtyTape, false,
     {0.80f, 0.40f, 0.50f, 0.25f, 0.50f, 0.85f, 0.70f, 0.50f, 0.50f, 0.20f, 0.60f, 0.20f}},
    // Regular grains at the fastest rate (Density fully left: 130.8 Hz, C3),
    // each very short and reading the newest audio: every note rings at C3 and
    // its harmonics, a metallic resonance. Nudging Density right lowers the
    // pitch (a semitone per 0.0052).
    {"resonance", "Resonance", Quality::kDigital, false,
     {0.00f, 0.00f, 0.05f, 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.00f, 0.50f, 0.10f}},
    // The smooth frozen texture of docs/evidence/P1-freeze-investigation.md:
    // Density 0.25, Size 0.75, Shape 0.70, Pitch 0 st, Time Random 0.70 (+14 %).
    // Freeze stays off on recall: play into the buffer, then freeze.
    {"suspension", "Suspension", Quality::kDigital, false,
     {0.25f, 0.20f, 0.75f, 0.70f, 0.50f, 0.70f, 0.50f, 0.50f, 0.50f, 0.00f, 0.70f, 0.40f}},
    // Dirty Tape's saturation, wow and flutter, with long grains and a little
    // random pitch.
    {"degraded-memory", "Degraded Memory", Quality::kDirtyTape, false,
     {0.75f, 0.45f, 0.70f, 0.55f, 0.50f, 0.65f, 0.60f, 0.50f, 0.58f, 0.25f, 0.60f, 0.30f}},
}};

}  // namespace fracture
