// FRACTURE — oracle: unmodified upstream beads::Processor at its own cadence.
// Renders every scenario in tests/scenarios.h to <dir>/<name>.f32 (interleaved
// float32 stereo) and prints level statistics. Links beads_pristine only.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#include <sys/stat.h>

#include <cmath>
#include <cstdio>
#include <cstring>
#include <memory>

#include "scenarios.h"
#include "stmlib/utils/random.h"

#ifdef FRACTURE_RNG_PATCHED
#error "the oracle must build against unmodified upstream"
#endif

// Same memory layout as upstream's desktop test and the hardware.
static uint8_t block_1[512 * 1024];
static uint8_t block_2[256 * 1024];
static uint16_t reverb_buffer[32768];

int main(int argc, char** argv) {
  const char* dir = argc > 1 ? argv[1] : "oracle";
  mkdir(dir, 0755);
  int failures = 0;
  for (const auto& s : scenarios::All()) {
    // Fresh boot for every scenario: zeroed memory, upstream's initial seed.
    std::memset(block_1, 0, sizeof(block_1));
    std::memset(block_2, 0, sizeof(block_2));
    std::memset(reverb_buffer, 0, sizeof(reverb_buffer));
    stmlib::Random::Seed(0x21);
    uint8_t* buffers[3] = {block_1, block_1 + 256 * 1024, block_2};

    std::unique_ptr<beads::Processor> proc(new beads::Processor());
    proc->Init(buffers, reverb_buffer);
    proc->Configure(s.media, s.mono);

    std::string path = std::string(dir) + "/" + s.name + ".f32";
    FILE* fp = std::fopen(path.c_str(), "wb");
    if (!fp) { std::perror(path.c_str()); return 2; }

    scenarios::Input input(s.rate);
    scenarios::Controls c;
    double sum_sq = 0.0, peak = 0.0;
    bool finite = true;
    const int blocks = scenarios::NumBlocks(s);
    for (int b = 0; b < blocks; ++b) {
      beads::FloatFrame in[12], out[12];
      bool freeze[12];
      for (int i = 0; i < s.quantum; ++i) {
        in[i] = input.Next();
        if (s.mono) in[i].r = in[i].l;
      }
      scenarios::MakeControls(s, b, &c);
      for (int i = 0; i < s.quantum; ++i) freeze[i] = c.freeze;
      proc->Process(c.seed, nullptr, freeze, c.density, c.p, c.mix, in, out,
                    s.quantum);
      std::fwrite(out, sizeof(beads::FloatFrame), s.quantum, fp);
      for (int i = 0; i < s.quantum; ++i) {
        finite = finite && std::isfinite(out[i].l) && std::isfinite(out[i].r);
        sum_sq += double(out[i].l) * out[i].l + double(out[i].r) * out[i].r;
        peak = std::fmax(peak, std::fmax(std::fabs(out[i].l), std::fabs(out[i].r)));
      }
    }
    std::fclose(fp);
    const double rms = std::sqrt(sum_sq / (2.0 * blocks * s.quantum));
    const bool ok = finite && rms > 1e-4;
    failures += !ok;
    std::printf("%-22s %5d Hz q=%2d  rms %.4f  peak %.4f  %s\n", s.name.c_str(),
                s.rate, s.quantum, rms, peak, ok ? "ok" : "FAIL (silent or non-finite)");
  }
  return failures ? 1 : 0;
}
