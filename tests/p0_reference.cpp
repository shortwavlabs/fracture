// FRACTURE — musical regression reference for the approved P0 sound.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.
//
// Renders the host-rate engine (pot laws, rate bridge, Beads core) for every
// quality, host rate and settings case, in 64-frame host blocks.
//
//   fracture_p0_reference write <dir>          digests to stdout; 48 kHz renders to <dir>
//   fracture_p0_reference check <digests> [dir] compare; residuals against renders in dir
//
// check also reads <digests directory>/p0-intended-differences.txt: lines
// "medium <name> <reason>" and "<key> <digest>". A render that differs from P0
// passes (INTENDED, with its residual when renders are given) only if its key is
// listed with exactly that digest; any other difference fails.
//
// Digests are FNV-1a 64 of the interleaved float32 output, one file per CPU
// architecture (the header names the toolchains that wrote it): arm64 clang
// contracts a*b+c into fused multiply-adds, x86-64 builds do not. A build is
// compared whenever its architecture matches; a file for another architecture
// is NOT COMPARED (exit 3). See docs/evidence/P1-verification.md (P1A).

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <set>
#include <sstream>
#include <string>
#include <vector>

#include "engine.h"
#include "scenarios.h"

using fracture::Engine;
using fracture::EngineSettings;
using fracture::Quality;

namespace {

constexpr double kRates[] = {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};
constexpr int kBlock = 64;
constexpr double kSeconds = 4.0;
const char* kQualityNames[] = {"digital", "vintage", "clean", "dirty"};

struct Case {
  const char* name;
  bool mono;
  void (*settings)(EngineSettings* s, double t);
};

// The approved P0 plug-in defaults, mono guitar input.
void Defaults(EngineSettings* s, double) {
  auto& p = s->pots;
  p.density = 0.9f; p.time = 0.2f; p.size = 0.55f; p.shape = 0.4f; p.pitch = 0.5f;
  p.time_random = p.size_random = p.shape_random = p.pitch_random = 0.5f;
  p.feedback = 0.3f; p.mix = 0.6f; p.reverb = 0.3f;
}

// Reverse grains, +12 st, randomizers in both directions, high feedback/reverb.
void Busy(EngineSettings* s, double) {
  auto& p = s->pots;
  p.density = 0.75f; p.time = 0.05f; p.size = 0.3f; p.shape = 0.7f; p.pitch = 11.0f / 12.0f;
  p.time_random = 0.8f; p.size_random = 0.25f; p.shape_random = 0.7f; p.pitch_random = 0.35f;
  p.feedback = 0.6f; p.mix = 0.8f; p.reverb = 0.6f;
}

// Delay mode, Freeze from 2 s, gated Seed pressed for 10 ms every 0.5 s.
void DelayFreezeSeed(EngineSettings* s, double t) {
  auto& p = s->pots;
  p.density = 0.7f; p.time = 0.3f; p.size = 1.0f; p.shape = 0.5f; p.pitch = 0.5f;
  p.time_random = p.size_random = p.shape_random = p.pitch_random = 0.5f;
  p.feedback = 0.5f; p.mix = 0.7f; p.reverb = 0.4f;
  s->freeze = t >= 2.0;
  s->seed_gated = true;
  s->seed_pressed = std::fmod(t, 0.5) < 0.01;
}

const Case kCases[] = {
    {"defaults", true, Defaults},
    {"busy", false, Busy},
    {"delay_freeze_seed", true, DelayFreezeSeed},
};

uint64_t Fnv1a(const std::vector<float>& v) {
  uint64_t h = 1469598103934665603ull;
  const auto* b = reinterpret_cast<const unsigned char*>(v.data());
  for (size_t i = 0; i < v.size() * sizeof(float); ++i) {
    h ^= b[i];
    h *= 1099511628211ull;
  }
  return h;
}

std::vector<float> Render(const Case& c, int quality, double rate) {
  EngineSettings s;
  s.quality = static_cast<Quality>(quality);
  c.settings(&s, 0.0);
  Engine e;
  e.Prepare(rate, s, c.mono);
  scenarios::Input input{int(rate)};
  const int frames = int(kSeconds * rate);
  std::vector<float> out(size_t(frames) * 2);
  std::vector<float> il(kBlock), ir(kBlock), ol(kBlock), orr(kBlock);
  for (int pos = 0; pos < frames; pos += kBlock) {
    const int n = std::min(kBlock, frames - pos);
    for (int i = 0; i < n; ++i) {
      const beads::FloatFrame f = input.Next();
      il[i] = f.l;
      ir[i] = f.r;
    }
    c.settings(&s, double(pos) / rate);
    e.Process(il.data(), c.mono ? nullptr : ir.data(), ol.data(), orr.data(), n, s);
    for (int i = 0; i < n; ++i) {
      out[2 * size_t(pos + i)] = ol[i];
      out[2 * size_t(pos + i) + 1] = orr[i];
    }
  }
  if (e.fifo_errors() != 0) std::fprintf(stderr, "fifo errors in %s\n", c.name);
  return out;
}

std::string Key(const Case& c, int q, double rate) {
  return std::string(c.name) + "/" + kQualityNames[q] + "/" + std::to_string(int(rate));
}

const char* Arch() {
#if defined(__aarch64__) || defined(_M_ARM64)
  return "arm64";
#else
  return "x86_64";
#endif
}

std::string Toolchain() {
  std::ostringstream t;
#if defined(__APPLE__)
  t << "macos";
#elif defined(_WIN32)
  t << "windows";
#else
  t << "linux";
#endif
  t << "-" << Arch();
#if defined(__clang__)
  t << "-clang" << __clang_major__;
#elif defined(_MSC_VER)
  t << "-msvc" << _MSC_VER;
#elif defined(__GNUC__)
  t << "-gcc" << __GNUC__;
#endif
  return t.str();
}

double Rms(const std::vector<float>& v) {
  double a = 0.0;
  for (float x : v) a += double(x) * x;
  return std::sqrt(a / double(v.size()));
}

}  // namespace

int main(int argc, char** argv) {
  if (argc < 3 || (std::strcmp(argv[1], "write") && std::strcmp(argv[1], "check"))) {
    std::fprintf(stderr, "usage: %s write <dir> | check <digests> [dir]\n", argv[0]);
    return 2;
  }
  const bool write = !std::strcmp(argv[1], "write");
  const std::string dir = write ? argv[2] : (argc > 3 ? argv[3] : "");
  std::map<std::string, std::string> want;
  std::string want_toolchain;
  if (!write) {
    std::ifstream f(argv[2]);
    std::string line;
    while (std::getline(f, line)) {
      if (line.rfind("# toolchain ", 0) == 0) want_toolchain = line.substr(12);
      if (line.empty() || line[0] == '#') continue;
      std::istringstream l(line);
      std::string key, digest;
      l >> key >> digest;
      want[key] = digest;
    }
    if (want.empty()) {
      std::fprintf(stderr, "no digests in %s\n", argv[2]);
      return 2;
    }
  }
  std::set<std::string> intended;                // "<key> <digest>"
  std::map<std::string, std::string> reasons;    // medium -> reason
  if (!write) {
    std::string path = argv[2];
    const size_t slash = path.find_last_of("/\\");
    path = (slash == std::string::npos ? std::string(".") : path.substr(0, slash)) +
           "/p0-intended-differences.txt";
    std::ifstream f(path);
    std::string line;
    while (std::getline(f, line)) {
      if (line.empty() || line[0] == '#') continue;
      std::istringstream l(line);
      std::string first, second, rest;
      l >> first >> second;
      std::getline(l, rest);
      if (first == "medium") reasons[second] = rest.empty() ? "" : rest.substr(1);
      else intended.insert(first + " " + second);
    }
  }
  const bool comparable = write || want_toolchain.find(std::string("-") + Arch()) != std::string::npos;
  if (write) std::printf("# toolchain %s\n", Toolchain().c_str());
  int differ = 0, total = 0, as_intended = 0;
  for (const Case& c : kCases) {
    for (int q = 0; q < fracture::kNumQualities; ++q) {
      for (double rate : kRates) {
        const std::vector<float> out = Render(c, q, rate);
        char digest[17];
        std::snprintf(digest, sizeof(digest), "%016llx", (unsigned long long)Fnv1a(out));
        const std::string key = Key(c, q, rate);
        const std::string file = dir + "/" + c.name + "_" + kQualityNames[q] + "_48000.f32";
        ++total;
        if (write) {
          std::printf("%s %s rms %.5f\n", key.c_str(), digest, Rms(out));
          if (rate == 48000.0 && !dir.empty()) {
            std::ofstream o(file, std::ios::binary);
            o.write(reinterpret_cast<const char*>(out.data()), std::streamsize(out.size() * sizeof(float)));
          }
          continue;
        }
        const bool same = want.count(key) && want[key] == digest;
        if (same) continue;
        const bool listed = intended.count(key + " " + digest) != 0;
        if (listed) ++as_intended; else ++differ;
        std::printf("%s: %s (%s vs %s)", listed ? "INTENDED" : "differs", key.c_str(), digest,
                    want.count(key) ? want[key].c_str() : "missing");
        std::ifstream ref(file, std::ios::binary);
        if (rate == 48000.0 && ref) {
          std::vector<float> r(out.size());
          ref.read(reinterpret_cast<char*>(r.data()), std::streamsize(r.size() * sizeof(float)));
          double err = 0.0, peak = 0.0;
          for (size_t i = 0; i < r.size(); ++i) {
            const double d = double(out[i]) - r[i];
            err += d * d;
            peak = std::max(peak, std::fabs(d));
          }
          const double ref_rms = Rms(r);
          std::printf(": residual %.1f dB re. P0 RMS, peak %.2e",
                      20.0 * std::log10(std::sqrt(err / r.size()) / ref_rms + 1e-30), peak);
        }
        std::printf("\n");
      }
    }
  }
  if (write) return 0;
  if (!comparable) {
    std::printf("NOT COMPARED: digests are for %s, this build is %s (%d of %d differ)\n",
                want_toolchain.c_str(), Toolchain().c_str(), differ, total);
    return 3;
  }
  if (want_toolchain != Toolchain())
    std::printf("digests written by %s, compared on %s\n", want_toolchain.c_str(), Toolchain().c_str());
  for (const auto& r : reasons) std::printf("intended difference, %s: %s\n", r.first.c_str(), r.second.c_str());
  if (differ) {
    std::printf("%d of %d renders differ from P0 unexpectedly (%d as intended)\n", differ, total, as_intended);
  } else {
    std::printf("%d of %d renders identical to P0, %d differ as intended\n", total - as_intended, total, as_intended);
  }
  return differ ? 1 : 0;
}
