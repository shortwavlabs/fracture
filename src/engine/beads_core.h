// FRACTURE — Beads integration core.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// Owns one upstream beads::Processor with its own memory and its own random
// generator state. No JUCE, no allocation after construction.

#ifndef FRACTURE_ENGINE_BEADS_CORE_H_
#define FRACTURE_ENGINE_BEADS_CORE_H_

#include <cstddef>
#include <cstdint>
#include <memory>
#include <vector>

#include "beads/dsp/processor.h"

namespace fracture {

// Parameter order (stable for automation); not the upstream enum order.
enum class Quality { kDigital = 0, kVintageDigital, kCleanTape, kDirtyTape };
constexpr int kNumQualities = 4;

beads::Processor::Media ToMedia(Quality q);
// Processor input/output cadence (beads::Processor::sample_rate()).
int NativeRate(Quality q);
// Firmware block size: native rate / 4000 Hz (beads.cc kBlockRate).
inline int Quantum(Quality q) { return NativeRate(q) / 4000; }
constexpr int kMaxQuantum = 12;

// Everything beads::Processor::Process takes per block, already in its units.
struct NativeControls {
  beads::Parameters parameters;
  beads::ModulatedParameter density;
  beads::Processor::MixParameters mix;
  beads::SeedButtonState seed_button;
  bool freeze;
};

class BeadsCore {
 public:
  static constexpr uint32_t kUpstreamSeed = 0x21;  // stmlib random.cc

  // Allocates. |fill| pre-fills every byte of engine memory before Init, so a
  // test can show that no output depends on uninitialized state.
  explicit BeadsCore(uint32_t seed = kUpstreamSeed, uint8_t fill = 0);
  ~BeadsCore();
  BeadsCore(const BeadsCore&) = delete;

  // Back to the state the constructor left (memory, processor, random
  // state), so that rendering again after a host's prepare is identical.
  // No allocation; clears 832 KiB, so not for the audio thread.
  void Reset();
  BeadsCore& operator=(const BeadsCore&) = delete;

  // Real-time safe (no allocation); clears the delay memory, as upstream does.
  void Configure(Quality quality, bool mono);
  Quality quality() const { return quality_; }
  bool mono() const { return mono_; }

  // |size| must equal Quantum(quality()).
  void Process(const NativeControls& controls,
               const beads::FloatFrame* in,
               beads::FloatFrame* out,
               size_t size);

 private:
  // Hardware memory map (beads.cc): 512 KiB + 256 KiB as three 256 KiB banks.
  static constexpr size_t kBankSize = 256 * 1024;
  static constexpr size_t kReverbSamples = 32768;

  std::vector<uint8_t> delay_memory_;
  std::vector<uint16_t> reverb_memory_;
  std::unique_ptr<unsigned char[]> processor_storage_;
  beads::Processor* processor_ = nullptr;
  const uint32_t seed_;
  const uint8_t fill_;
  uint32_t rng_state_;
  Quality quality_ = Quality::kDigital;
  bool mono_ = false;
};

}  // namespace fracture

#endif  // FRACTURE_ENGINE_BEADS_CORE_H_
