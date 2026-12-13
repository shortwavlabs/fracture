// FRACTURE — Beads integration core.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#include "beads_core.h"

#include <cassert>
#include <algorithm>
#include <cstring>
#include <new>

#include "stmlib/utils/random.h"
#include "beads/dsp/delay_line.h"

// The delay buffer sizes assume these item sizes (beads/dsp/delay_line.h).
// The overlay makes the 12-bit items portable; this proves it on each compiler.
static_assert(sizeof(beads::Item<beads::RESOLUTION_16_BIT, 2>) == 4, "16-bit stereo item");
static_assert(sizeof(beads::Item<beads::RESOLUTION_12_BIT, 2>) == 3, "12-bit stereo item");
static_assert(sizeof(beads::Item<beads::RESOLUTION_12_BIT, 1>) == 3, "12-bit mono item pair");
static_assert(sizeof(beads::Item<beads::RESOLUTION_8_BIT, 2>) == 2, "8-bit stereo item");
static_assert(sizeof(beads::Item<beads::RESOLUTION_8_BIT, 1>) == 1, "8-bit mono item");

#ifndef FRACTURE_RNG_PATCHED
#error "BeadsCore needs the instance-safe stmlib random overlay (src/engine/overlay)"
#endif

namespace fracture {

static_assert(alignof(beads::Processor) <= __STDCPP_DEFAULT_NEW_ALIGNMENT__,
              "processor storage alignment");

beads::Processor::Media ToMedia(Quality q) {
  switch (q) {
    case Quality::kVintageDigital: return beads::Processor::MEDIA_VINTAGE_DIGITAL;
    case Quality::kCleanTape:      return beads::Processor::MEDIA_CLEAN_TAPE;
    case Quality::kDirtyTape:      return beads::Processor::MEDIA_DIRTY_TAPE;
    case Quality::kDigital:
    default:                       return beads::Processor::MEDIA_DIGITAL;
  }
}

int NativeRate(Quality q) {
  // Mirrors beads::Processor::sample_rate() with ENABLE_HARDWARE_24K.
  switch (q) {
    case Quality::kVintageDigital: return 32000;
    case Quality::kDirtyTape:      return 24000;
    case Quality::kCleanTape:      // 48 kHz I/O, 24 kHz core (ratio 2)
    case Quality::kDigital:
    default:                       return 48000;
  }
}

BeadsCore::BeadsCore(uint32_t seed, uint8_t fill)
    : delay_memory_(3 * kBankSize, fill),
      reverb_memory_(kReverbSamples, static_cast<uint16_t>(fill * 0x0101u)),
      processor_storage_(new unsigned char[sizeof(beads::Processor)]),
      seed_(seed),
      fill_(fill) {
  Reset();
}

void BeadsCore::Reset() {
  if (processor_) processor_->~Processor();
  std::fill(delay_memory_.begin(), delay_memory_.end(), fill_);
  std::fill(reverb_memory_.begin(), reverb_memory_.end(), static_cast<uint16_t>(fill_ * 0x0101u));
  std::memset(processor_storage_.get(), fill_, sizeof(beads::Processor));
  processor_ = new (processor_storage_.get()) beads::Processor();
  rng_state_ = seed_;
  quality_ = Quality::kDigital;
  mono_ = false;

  uint8_t* banks[3] = {
    delay_memory_.data(),
    delay_memory_.data() + kBankSize,
    delay_memory_.data() + 2 * kBankSize,
  };
  stmlib::Random::Seed(rng_state_);
  processor_->Init(banks, reverb_memory_.data());  // Configures MEDIA_DIGITAL, stereo
  rng_state_ = stmlib::Random::state();
}

BeadsCore::~BeadsCore() {
  processor_->~Processor();
}

void BeadsCore::Configure(Quality quality, bool mono) {
  quality_ = quality;
  mono_ = mono;
  stmlib::Random::Seed(rng_state_);
  processor_->Configure(ToMedia(quality), mono);
  rng_state_ = stmlib::Random::state();
}

void BeadsCore::Process(const NativeControls& c,
                        const beads::FloatFrame* in,
                        beads::FloatFrame* out,
                        size_t size) {
  assert(size == static_cast<size_t>(Quantum(quality_)));
  bool freeze[kMaxQuantum];
  for (size_t i = 0; i < size; ++i) freeze[i] = c.freeze;

  // The generator state lives in this instance; the thread_local in stmlib is
  // only borrowed for the duration of the call.
  stmlib::Random::Seed(rng_state_);
  processor_->Process(c.seed_button, nullptr, freeze, c.density, c.parameters,
                      c.mix, in, out, size);
  rng_state_ = stmlib::Random::state();
}

}  // namespace fracture
