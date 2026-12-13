// FRACTURE — Beads integration core.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#include "beads_core.h"

#include <cassert>
#include <cstring>
#include <new>

#include "stmlib/utils/random.h"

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
      rng_state_(seed) {
  std::memset(processor_storage_.get(), fill, sizeof(beads::Processor));
  processor_ = new (processor_storage_.get()) beads::Processor();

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
