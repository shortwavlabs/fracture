// FRACTURE — engine tests (no JUCE). Usage: fracture_tests <oracle dir>
// Run beads_oracle first; ctest orders them.
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#include <algorithm>
#include <cmath>
#include <complex>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <string>
#include <thread>
#include <vector>

#include "engine.h"
#include "factory_presets.h"
#include "resampler.h"
#include "scenarios.h"

using fracture::BeadsCore;
using fracture::Engine;
using fracture::EngineSettings;
using fracture::Quality;

static int g_failures = 0;
#define CHECK(cond, ...)                                              \
  do {                                                                \
    if (!(cond)) {                                                    \
      ++g_failures;                                                   \
      std::printf("  FAIL %s:%d: %s — ", __FILE__, __LINE__, #cond);  \
      std::printf(__VA_ARGS__);                                       \
      std::printf("\n");                                              \
    }                                                                 \
  } while (0)

static Quality FromMedia(beads::Processor::Media m) {
  switch (m) {
    case beads::Processor::MEDIA_VINTAGE_DIGITAL: return Quality::kVintageDigital;
    case beads::Processor::MEDIA_CLEAN_TAPE: return Quality::kCleanTape;
    case beads::Processor::MEDIA_DIRTY_TAPE: return Quality::kDirtyTape;
    default: return Quality::kDigital;
  }
}

static std::vector<beads::FloatFrame> RenderCore(const scenarios::Scenario& s,
                                                 uint32_t seed = 0x21,
                                                 uint8_t fill = 0) {
  BeadsCore core(seed, fill);
  core.Configure(FromMedia(s.media), s.mono);
  scenarios::Input input(s.rate);
  scenarios::Controls c;
  fracture::NativeControls nc;
  std::vector<beads::FloatFrame> out;
  const int blocks = scenarios::NumBlocks(s);
  out.resize(size_t(blocks) * s.quantum);
  for (int b = 0; b < blocks; ++b) {
    beads::FloatFrame in[12];
    for (int i = 0; i < s.quantum; ++i) {
      in[i] = input.Next();
      if (s.mono) in[i].r = in[i].l;
    }
    scenarios::MakeControls(s, b, &c);
    nc.parameters = c.p;
    nc.density = c.density;
    nc.mix = c.mix;
    nc.seed_button = c.seed;
    nc.freeze = c.freeze;
    core.Process(nc, in, &out[size_t(b) * s.quantum], s.quantum);
  }
  return out;
}

static bool LoadOracle(const std::string& dir, const std::string& name,
                       std::vector<beads::FloatFrame>* out) {
  FILE* fp = std::fopen((dir + "/" + name + ".f32").c_str(), "rb");
  if (!fp) return false;
  std::fseek(fp, 0, SEEK_END);
  const long bytes = std::ftell(fp);
  std::fseek(fp, 0, SEEK_SET);
  out->resize(size_t(bytes) / sizeof(beads::FloatFrame));
  const size_t got = std::fread(out->data(), sizeof(beads::FloatFrame), out->size(), fp);
  std::fclose(fp);
  return got == out->size();
}

// --foreign: the oracle renders were made by another platform's pristine build
// (MSVC cannot build the pristine sources). The core is then measured against
// them, and tests 2 and 3 use this binary's own core render as their reference.
static bool g_foreign = false;

static void PrintResidual(const std::vector<beads::FloatFrame>& a,
                          const std::vector<beads::FloatFrame>& b) {
  double err = 0.0, ref = 0.0, peak = 0.0;
  const size_t n = std::min(a.size(), b.size());
  for (size_t i = 0; i < n; ++i) {
    const double dl = double(a[i].l) - b[i].l, dr = double(a[i].r) - b[i].r;
    err += dl * dl + dr * dr;
    ref += double(b[i].l) * b[i].l + double(b[i].r) * b[i].r;
    peak = std::max(peak, std::max(std::fabs(dl), std::fabs(dr)));
  }
  std::printf("    residual %.1f dB re. reference RMS, peak %.3g, %zu vs %zu frames\n",
              10.0 * std::log10(err / (ref + 1e-30) + 1e-30), peak, a.size(), b.size());
}

static bool LoadReference(const std::string& dir, const scenarios::Scenario& s,
                          std::vector<beads::FloatFrame>* out) {
  if (g_foreign) {
    *out = RenderCore(s, 0x21, 0);
    return true;
  }
  return LoadOracle(dir, s.name, out);
}

static bool Identical(const std::vector<beads::FloatFrame>& a,
                      const std::vector<beads::FloatFrame>& b, size_t* first_diff) {
  if (a.size() != b.size()) { *first_diff = 0; return false; }
  for (size_t i = 0; i < a.size(); ++i) {
    if (std::memcmp(&a[i], &b[i], sizeof(beads::FloatFrame)) != 0) {
      *first_diff = i;
      return false;
    }
  }
  return true;
}

// --- 1. Integrated core vs unmodified upstream, every scenario --------------

static void TestCoreMatchesOracle(const std::string& dir) {
  std::printf("core vs upstream oracle (bit-exact, native cadence)\n");
  for (const auto& s : scenarios::All()) {
    std::vector<beads::FloatFrame> oracle;
    if (!LoadOracle(dir, s.name, &oracle)) {
      CHECK(false, "missing oracle render %s (run beads_oracle %s)", s.name.c_str(), dir.c_str());
      continue;
    }
    size_t diff = 0;
    const std::vector<beads::FloatFrame> core = RenderCore(s);
    const bool same = Identical(core, oracle, &diff);
    if (g_foreign) {
      std::printf("  %-22s %s (MEASURED against another platform's oracle, not a bit-exact gate)\n",
                  s.name.c_str(), same ? "identical" : "differs");
      if (!same) PrintResidual(core, oracle);
      continue;
    }
    CHECK(same, "%s differs from upstream at frame %zu", s.name.c_str(), diff);
    std::printf("  %-22s %s\n", s.name.c_str(), same ? "identical" : "DIFFERENT");
    if (!same) PrintResidual(core, oracle);
  }
}

// --- 2. No dependence on uninitialized memory -------------------------------

static void TestFillIndependence(const std::string& dir) {
  std::printf("0xFF-filled engine memory renders like upstream\n");
  for (const auto& s : scenarios::All()) {
    if (s.name != "digital_granular" && s.name != "dirty_tape_mono" &&
        s.name != "digital_delay") continue;
    std::vector<beads::FloatFrame> oracle;
    if (!LoadReference(dir, s, &oracle)) {
      CHECK(false, "missing oracle render %s", s.name.c_str());
      continue;
    }
    size_t diff = 0;
    CHECK(Identical(RenderCore(s, 0x21, 0xFF), oracle, &diff),
          "%s with 0xFF fill differs at frame %zu", s.name.c_str(), diff);
  }
}

// --- 3. Instance isolation ---------------------------------------------------

static void TestInstanceIsolation(const std::string& dir) {
  std::printf("instance isolation (interleaved, two threads, seeds)\n");
  const auto all = scenarios::All();
  const auto& s = all[1];  // digital_random_mono: all four randomizers active
  std::vector<beads::FloatFrame> oracle;
  if (!LoadReference(dir, s, &oracle)) { CHECK(false, "no oracle"); return; }

  // Interleaved on one thread: A and B alternate blocks.
  {
    BeadsCore a, b;
    a.Configure(FromMedia(s.media), s.mono);
    b.Configure(FromMedia(s.media), s.mono);
    scenarios::Input in_a(s.rate), in_b(s.rate);
    std::vector<beads::FloatFrame> out_a, out_b;
    scenarios::Controls c;
    fracture::NativeControls nc;
    for (int blk = 0; blk < scenarios::NumBlocks(s); ++blk) {
      scenarios::MakeControls(s, blk, &c);
      nc = {c.p, c.density, c.mix, c.seed, c.freeze};
      beads::FloatFrame x[12], y[12];
      for (int i = 0; i < s.quantum; ++i) { x[i] = in_a.Next(); x[i].r = x[i].l; }
      a.Process(nc, x, y, s.quantum);
      out_a.insert(out_a.end(), y, y + s.quantum);
      for (int i = 0; i < s.quantum; ++i) { x[i] = in_b.Next(); x[i].r = x[i].l; }
      b.Process(nc, x, y, s.quantum);
      out_b.insert(out_b.end(), y, y + s.quantum);
    }
    size_t d = 0;
    CHECK(Identical(out_a, oracle, &d), "interleaved instance A differs at %zu", d);
    CHECK(Identical(out_b, oracle, &d), "interleaved instance B differs at %zu", d);
  }
  // Two threads at once.
  {
    std::vector<beads::FloatFrame> r1, r2;
    std::thread t1([&] { r1 = RenderCore(s); });
    std::thread t2([&] { r2 = RenderCore(s); });
    t1.join();
    t2.join();
    size_t d = 0;
    CHECK(Identical(r1, oracle, &d), "thread 1 differs at %zu", d);
    CHECK(Identical(r2, oracle, &d), "thread 2 differs at %zu", d);
  }
  // A different seed gives a different (but valid) texture; the same seed repeats.
  {
    size_t d = 0;
    CHECK(!Identical(RenderCore(s, 7), oracle, &d), "seed has no effect");
    CHECK(Identical(RenderCore(s, 7), RenderCore(s, 7), &d), "seed 7 not repeatable");
  }
}

// --- 4. Pot laws ---------------------------------------------------------------

static void TestPotLaws() {
  using fracture::ApplyPotLaw;
  using fracture::PotLaw;
  std::printf("pot laws (cv_reader.h)\n");
  CHECK(ApplyPotLaw(PotLaw::kDetune, 0.5f) == 0.0f, "pitch center not unity");
  CHECK(ApplyPotLaw(PotLaw::kDetune, 11.0f / 12.0f) == 12.0f, "+12 detent: %f",
        ApplyPotLaw(PotLaw::kDetune, 11.0f / 12.0f));
  CHECK(ApplyPotLaw(PotLaw::kDetune, 1.0f / 12.0f) == -12.0f, "-12 detent: %f",
        ApplyPotLaw(PotLaw::kDetune, 1.0f / 12.0f));
  CHECK(std::fabs(ApplyPotLaw(PotLaw::kDetune, 1.0f) - 24.0f) < 1e-3f, "max %f",
        ApplyPotLaw(PotLaw::kDetune, 1.0f));
  CHECK(std::fabs(ApplyPotLaw(PotLaw::kDetune, 0.0f) + 24.0f) < 1e-3f, "min %f",
        ApplyPotLaw(PotLaw::kDetune, 0.0f));
  CHECK(ApplyPotLaw(PotLaw::kAttenuverter, 0.5f) == 0.0f, "random center not off");
  CHECK(ApplyPotLaw(PotLaw::kAttenuverter, 0.52f) == 0.0f, "dead zone missing");
  // (2 / 0.47) * 0.5 * (0.5 - 0.03) = 1: full-scale amount at either end.
  CHECK(std::fabs(ApplyPotLaw(PotLaw::kAttenuverter, 1.0f) - 1.0f) < 1e-3f, "max %f",
        ApplyPotLaw(PotLaw::kAttenuverter, 1.0f));
  CHECK(std::fabs(ApplyPotLaw(PotLaw::kAttenuverter, 0.0f) + 1.0f) < 1e-3f, "min %f",
        ApplyPotLaw(PotLaw::kAttenuverter, 0.0f));
  CHECK(ApplyPotLaw(PotLaw::kNormal, 0.25f) == 0.25f, "normal law");
}

// --- Engine helpers --------------------------------------------------------------

struct Render {
  std::vector<float> l, r;
};

// Guitar-like mono input at |rate|.
static std::vector<float> Guitar(double rate, double seconds) {
  scenarios::Input in{int(rate)};
  std::vector<float> x(size_t(rate * seconds));
  for (auto& v : x) v = in.Next().l;
  return x;
}

static Render RunEngine(Engine& e, const std::vector<float>& in_l,
                        const std::vector<float>* in_r, const EngineSettings& s,
                        const std::function<int(size_t)>& block_size,
                        const std::function<void(size_t, EngineSettings&)>& automate = {}) {
  Render out;
  out.l.resize(in_l.size());
  out.r.resize(in_l.size());
  EngineSettings cur = s;
  size_t pos = 0, call = 0;
  while (pos < in_l.size()) {
    const size_t n = std::min(in_l.size() - pos, size_t(block_size(call++)));
    if (automate) automate(pos, cur);
    e.Process(&in_l[pos], in_r ? &(*in_r)[pos] : nullptr, &out.l[pos], &out.r[pos],
              int(n), cur);
    pos += n;
  }
  return out;
}

static EngineSettings GuitarDefault() {
  EngineSettings s;  // close to the plug-in's default preset
  s.pots.density = 0.65f; s.pots.time = 0.35f; s.pots.size = 0.55f;
  s.pots.shape = 0.40f; s.pots.feedback = 0.30f; s.pots.mix = 0.50f;
  s.pots.reverb = 0.30f;
  return s;
}

static double Rms(const std::vector<float>& x, size_t from = 0) {
  double acc = 0.0;
  for (size_t i = from; i < x.size(); ++i) acc += double(x[i]) * x[i];
  return std::sqrt(acc / double(std::max<size_t>(1, x.size() - from)));
}

static bool AllFinite(const Render& r, float* peak) {
  *peak = 0.0f;
  for (size_t i = 0; i < r.l.size(); ++i) {
    if (!std::isfinite(r.l[i]) || !std::isfinite(r.r[i])) return false;
    *peak = std::max(*peak, std::max(std::fabs(r.l[i]), std::fabs(r.r[i])));
  }
  return true;
}

// --- 5. Host block-size independence ---------------------------------------------

static const double kHostRates[] = {44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0};

static void TestBlockSizeIndependence() {
  std::printf("host block-size independence: 6 rates x 4 media, blocks 1024/32/1/0-37/random 0-2047\n");
  for (double rate : kHostRates) {
    for (int qi = 0; qi < fracture::kNumQualities; ++qi) {
      const Quality q = Quality(qi);
      EngineSettings s = GuitarDefault();
      s.quality = q;
      const auto x = Guitar(rate, 2.0);
      Render ref;
      bool first = true;
      for (int variant = 0; variant < 5; ++variant) {
        Engine e;
        e.Prepare(rate, s, true);
        uint32_t lcg = 99;
        auto sizes = [&](size_t call) {
          switch (variant) {
            case 0: return 1024;
            case 1: return 32;
            case 2: return 1;
            case 3: return int(call % 3 == 0 ? 0 : 37);  // includes empty blocks
            default: lcg = lcg * 1664525u + 1013904223u; return int(lcg >> 21);  // 0..2047
          }
        };
        Render r = RunEngine(e, x, nullptr, s, sizes);
        CHECK(e.fifo_errors() == 0, "fifo errors %llu", (unsigned long long)e.fifo_errors());
        bool finite = true;
        for (size_t i = 0; i < r.l.size(); ++i) finite = finite && std::isfinite(r.l[i]) && std::isfinite(r.r[i]);
        CHECK(finite, "%.0f Hz quality %d variant %d: non-finite output", rate, qi, variant);
        if (first) { ref = r; first = false; continue; }
        CHECK(r.l == ref.l && r.r == ref.r, "%.0f Hz quality %d variant %d differs",
              rate, int(q), variant);
      }
    }
  }
}

// --- 6. Latency, pass-through and bypass alignment ----------------------------

static void TestLatencyAndBypass() {
  std::printf("latency, dry path through the rate bridge, bypass\n");
  for (double rate : kHostRates) {
    for (int qi = 0; qi < fracture::kNumQualities; ++qi) {
      const Quality q = Quality(qi);
      // Mix fully dry, no reverb: upstream output is 0.75 * dry (processor.cc),
      // with digital's dry path exact and the others coloured by their media.
      EngineSettings s;
      s.quality = q;
      s.pots.mix = 0.0f;
      s.pots.reverb = 0.0f;
      s.pots.feedback = 0.0f;
      Engine e;
      e.Prepare(rate, s, true);
      const int lat = e.latency();
      std::vector<float> x(size_t(rate * 0.5));
      for (size_t i = 0; i < x.size(); ++i)
        x[i] = float(0.4 * std::sin(2.0 * M_PI * 997.0 * double(i) / rate));
      Render r = RunEngine(e, x, nullptr, s, [](size_t) { return 256; });
      double err = 0.0, ref = 0.0;
      for (size_t i = size_t(rate * 0.1); i < x.size(); ++i) {
        const double want = 0.75 * x[i - size_t(lat)];
        err += (r.l[i] - want) * (r.l[i] - want);
        ref += want * want;
      }
      const double db = 10.0 * std::log10(err / ref + 1e-30);
      const char* name = qi == 0 ? "digital" : qi == 1 ? "vintage digital"
                         : qi == 2 ? "clean tape" : "dirty tape";
      if (q != Quality::kDirtyTape) {
        // Digital and clean tape keep the dry path at full precision; vintage
        // quantizes it to 12 bits (processor.cc).
        const double limit = q == Quality::kVintageDigital ? -50.0 : -60.0;
        CHECK(db < limit, "%.0f Hz q%d dry error %.1f dB (latency %d)", rate, qi, db, lat);
        std::printf("  %6.0f Hz  %-16s latency %3d  dry-path error %7.1f dB\n", rate, name, lat, db);
      } else {
        // Dirty tape mu-law encodes the dry path and runs the output through
        // upstream's wow and flutter (a modulated delay), so compare levels.
        const double gain_db = 20.0 * std::log10(Rms(r.l, size_t(rate * 0.1)) /
                                                 (0.75 * Rms(x, size_t(rate * 0.1))));
        CHECK(std::fabs(gain_db) < 1.0, "%.0f Hz dirty tape dry gain %.2f dB", rate, gain_db);
        std::printf("  %6.0f Hz  %-16s latency %3d  dry-path gain  %+6.2f dB (wow/flutter)\n",
                    rate, name, lat, gain_db);
      }

      // Bypass: after the crossfade, output is the input delayed by the latency.
      EngineSettings b = GuitarDefault();
      b.quality = q;
      b.bypass = true;
      Engine eb;
      eb.Prepare(rate, b, true);
      const auto g = Guitar(rate, 0.5);
      Render rb = RunEngine(eb, g, nullptr, b, [](size_t) { return 333; });
      bool exact = true;
      for (size_t i = size_t(lat); i < g.size(); ++i)
        exact = exact && rb.l[i] == g[i - size_t(lat)] && rb.r[i] == g[i - size_t(lat)];
      CHECK(exact, "%.0f Hz q%d bypass is not the delayed input", rate, qi);
    }
  }
}

// --- 6b. The rate bridge: response, pitch, drift, aliasing ----------------------

// Complex amplitude of the |f| Hz component of y[from, to).
static std::complex<double> Tone(const std::vector<float>& y, double f, double rate,
                                 size_t from, size_t to) {
  std::complex<double> acc = 0.0;
  for (size_t i = from; i < to; ++i)
    acc += double(y[i]) * std::polar(1.0, -2.0 * M_PI * f * double(i) / rate);
  return acc * (2.0 / double(to - from));
}

static void TestRateBridge() {
  std::printf("rate bridge (Digital, Mix 0: output = 0.75 x input through host -> 48 kHz -> host)\n");
  EngineSettings s;
  s.pots.mix = 0.0f;
  s.pots.reverb = 0.0f;
  s.pots.feedback = 0.0f;
  auto sine = [](double f, double rate, double seconds, double amp) {
    std::vector<float> x(size_t(rate * seconds));
    for (size_t i = 0; i < x.size(); ++i) x[i] = float(amp * std::sin(2.0 * M_PI * f * double(i) / rate));
    return x;
  };
  for (double rate : kHostRates) {
    if (rate == 48000.0) continue;  // direct: covered by the oracle tests
    // Frequency response re. 0.75: flat to 75% of the lower Nyquist frequency
    // (16.5 kHz at 44.1 kHz, else 18 kHz). Above, the bridge's filter (cut at
    // 90% of it: 19.8 kHz, else 21.6 kHz) rolls off by design; reported only.
    const double flat_to = 0.75 * std::min(rate, 48000.0) / 2.0;
    double lo = 0.0, hi = 0.0;
    char line[256];
    int len = std::snprintf(line, sizeof(line), "  %6.0f Hz  response dB:", rate);
    for (double f : {20.0, 100.0, 1000.0, 5000.0, 10000.0, 15000.0, 18000.0, 20000.0}) {
      Engine e;
      e.Prepare(rate, s, true);
      const auto x = sine(f, rate, 0.5, 0.25);
      Render r = RunEngine(e, x, nullptr, s, [](size_t) { return 256; });
      const size_t from = size_t(rate * 0.1);
      const double db = 20.0 * std::log10(std::abs(Tone(r.l, f, rate, from, r.l.size())) / (0.75 * 0.25));
      if (f <= flat_to) {
        lo = std::min(lo, db);
        hi = std::max(hi, db);
      }
      len += std::snprintf(line + len, sizeof(line) - size_t(len), " %+.3f", db);
    }
    std::printf("%s (at 20, 100, 1k, 5k, 10k, 15k, 18k, 20k Hz)\n", line);
    CHECK(lo > -0.05 && hi < 0.05, "%.0f Hz: response %.3f..%.3f dB to %.0f Hz, want within 0.05 dB", rate, lo, hi, flat_to);
    // Pitch: phase of a 1 kHz tone at 1 s and at 9 s.
    {
      Engine e;
      e.Prepare(rate, s, true);
      const auto x = sine(1000.0, rate, 10.0, 0.25);
      Render r = RunEngine(e, x, nullptr, s, [](size_t) { return 512; });
      const size_t w = size_t(rate * 0.5);
      const double a = std::arg(Tone(r.l, 1000.0, rate, size_t(rate * 1.0), size_t(rate * 1.0) + w));
      const double b = std::arg(Tone(r.l, 1000.0, rate, size_t(rate * 9.0), size_t(rate * 9.0) + w));
      const double df = std::remainder(b - a, 2.0 * M_PI) / (2.0 * M_PI * 8.0);
      const double cents = 1200.0 * std::log2(1.0 + df / 1000.0);
      std::printf("           1 kHz pitch error %+.6f cents\n", cents);
      CHECK(std::fabs(cents) < 0.1, "%.0f Hz: pitch error %.4f cents", rate, cents);
    }
  }
  // Drift: 10 minutes at 44.1 kHz in irregular blocks; the output's delay
  // re. the input, from the phase of a 1 kHz tone, must not move.
  {
    const double rate = 44100.0;
    Engine e;
    e.Prepare(rate, s, true);
    const auto x = sine(1000.0, rate, 600.0, 0.25);
    uint32_t lcg = 7;
    Render r = RunEngine(e, x, nullptr, s, [&](size_t) { lcg = lcg * 1664525u + 1013904223u; return int(lcg >> 22); });
    const size_t w = size_t(rate * 0.5);
    const double a = std::arg(Tone(r.l, 1000.0, rate, size_t(rate * 1.0), size_t(rate * 1.0) + w));
    const double b = std::arg(Tone(r.l, 1000.0, rate, x.size() - w, x.size()));
    const double samples = -std::remainder(b - a, 2.0 * M_PI) / (2.0 * M_PI) * rate / 1000.0;
    std::printf("  10 minutes at 44.1 kHz, blocks 0..1023: delay moved %+.6f samples, fifo errors %llu\n",
                samples, (unsigned long long)e.fifo_errors());
    CHECK(std::fabs(samples) < 0.01 && e.fifo_errors() == 0, "drift %.4f samples", samples);
  }
  // The 32 kHz (Vintage) and 24 kHz (Dirty Tape) bridges, whose media colour
  // their dry path: host -> native -> host through the resamplers alone.
  for (double native : {32000.0, 24000.0}) {
    for (double rate : kHostRates) {
      fracture::Resampler down, up;
      down.Prepare(rate, native);
      up.Prepare(native, rate);
      auto round_trip = [&](double f, double seconds) {
        std::vector<float> y;
        y.reserve(size_t(rate * seconds) + 64);
        for (size_t i = 0; i < size_t(rate * seconds); ++i) {
          beads::FloatFrame in;
          in.l = in.r = float(0.25 * std::sin(2.0 * M_PI * f * double(i) / rate));
          down.Push(in, [&](beads::FloatFrame m) { up.Push(m, [&](beads::FloatFrame o) { y.push_back(o.l); }); });
        }
        down.Reset();
        up.Reset();
        return y;
      };
      const double flat_to = 0.75 * std::min(rate, native) / 2.0;
      double lo = 0.0, hi = 0.0;
      for (double f : {20.0, 100.0, 1000.0, 5000.0, flat_to}) {
        const auto y = round_trip(f, 0.5);
        const double db = 20.0 * std::log10(std::abs(Tone(y, f, rate, y.size() / 4, y.size())) / 0.25);
        lo = std::min(lo, db);
        hi = std::max(hi, db);
      }
      const auto y = round_trip(1000.0, 10.0);
      const size_t w = size_t(rate * 0.5);
      const double a = std::arg(Tone(y, 1000.0, rate, size_t(rate), size_t(rate) + w));
      const double b = std::arg(Tone(y, 1000.0, rate, y.size() - w, y.size()));
      const double cents = 1200.0 * std::log2(1.0 + std::remainder(b - a, 2.0 * M_PI) /
                                                        (2.0 * M_PI * (double(y.size() - w) / rate - 1.0)) / 1000.0);
      std::printf("  %6.0f Hz via %2.0f kHz: response %+.3f..%+.3f dB to %5.0f Hz, 1 kHz pitch error %+.6f cents\n",
                  rate, native / 1000.0, lo, hi, flat_to, cents);
      CHECK(lo > -0.05 && hi < 0.05 && std::fabs(cents) < 0.1, "%.0f Hz via %.0f: response or pitch", rate, native);
    }
  }
  // The limits in this test (0.05 dB, 0.1 cent, 0.01 sample, -75 dB) are
  // regression guards set from the first measurement (worst +0.025 dB,
  // 0.000000 cent, 0.000000 sample, -79.6 dB), not specifications.
  // Aliasing and imaging, each direction of the bridge alone: decimating, a
  // tone above the lower Nyquist frequency must not fold back (spur at
  // out - f); interpolating, the input's image (at in - f) must not pass.
  struct Case { double in, out, f, spur; };
  for (const Case& c : {Case{96000.0, 48000.0, 30000.0, 18000.0}, Case{96000.0, 48000.0, 26000.0, 22000.0},
                        Case{192000.0, 48000.0, 40000.0, 8000.0}, Case{48000.0, 44100.0, 23000.0, 21100.0},
                        Case{88200.0, 48000.0, 30000.0, 18000.0}, Case{48000.0, 32000.0, 20000.0, 12000.0},
                        Case{44100.0, 24000.0, 15000.0, 9000.0}, Case{192000.0, 24000.0, 20000.0, 4000.0},
                        Case{24000.0, 48000.0, 10000.0, 14000.0}, Case{32000.0, 44100.0, 12000.0, 20000.0},
                        Case{48000.0, 96000.0, 20000.0, 28000.0}}) {
    fracture::Resampler rs;
    rs.Prepare(c.in, c.out);
    std::vector<float> y;
    y.reserve(size_t(c.out * 1.1));
    for (size_t i = 0; i < size_t(c.in); ++i) {
      beads::FloatFrame f;
      f.l = f.r = float(0.5 * std::sin(2.0 * M_PI * c.f * double(i) / c.in));
      rs.Push(f, [&](beads::FloatFrame o) { y.push_back(o.l); });
    }
    const double db = 20.0 * std::log10(std::abs(Tone(y, c.spur, c.out, y.size() / 4, y.size())) / 0.5 + 1e-12);
    std::printf("  %6.0f -> %6.0f Hz: %5.0f Hz tone, spur at %5.0f Hz: %6.1f dB\n", c.in, c.out, c.f, c.spur, db);
    CHECK(db < -75.0, "%.0f -> %.0f Hz: spur %.1f dB", c.in, c.out, db);
  }
}

// --- 7. Feedback stability, long run, all rates and qualities -------------------

static void TestStability() {
  std::printf("stability: feedback 1, reverb 1, all randomizers, 30 s per case\n");
  for (double rate : {44100.0, 48000.0, 96000.0}) {
    for (int qi = 0; qi < fracture::kNumQualities; ++qi) {
      EngineSettings s;
      s.quality = Quality(qi);
      s.pots = {0.9f, 0.2f, 0.8f, 0.5f, 0.75f, 1.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f};
      Engine e;
      e.Prepare(rate, s, false);
      const auto l = Guitar(rate, 30.0);
      std::vector<float> rr(l);
      for (auto& v : rr) v *= 1.5f;  // hot stereo input, beyond full scale
      Render r = RunEngine(e, l, &rr, s, [](size_t c) { return int(64 + c % 900); });
      float peak = 0.0f;
      const bool finite = AllFinite(r, &peak);
      CHECK(finite, "%.0f Hz q%d non-finite output", rate, qi);
      CHECK(peak < 2.0f, "%.0f Hz q%d peak %f", rate, qi, peak);
      CHECK(Rms(r.l, r.l.size() / 2) > 1e-3, "%.0f Hz q%d silent", rate, qi);
      CHECK(e.fifo_errors() == 0, "%.0f Hz q%d fifo errors", rate, qi);
    }
  }
}

// --- 8. Wet output, freeze, seed, delay mode at the host boundary -----------------

static void TestBehaviour() {
  std::printf("wet output, freeze, seed, delay mode (48 kHz digital)\n");
  const double rate = 48000.0;
  auto x = Guitar(rate, 4.0);

  // Wet only, continuous seed: the granular output is audible. Time is near
  // the newest audio: with a mono input the digital buffer holds about 8 s,
  // and grains reading older positions would read the still-empty buffer.
  EngineSettings wet = GuitarDefault();
  wet.pots.mix = 1.0f;
  wet.pots.time = 0.1f;
  {
    Engine e;
    e.Prepare(rate, wet, true);
    Render r = RunEngine(e, x, nullptr, wet, [](size_t) { return 128; });
    CHECK(Rms(r.l, size_t(rate)) > 0.01, "wet output too quiet: %f", Rms(r.l, size_t(rate)));
  }
  // Freeze: input silenced after freezing, the frozen buffer keeps playing.
  {
    EngineSettings s = wet;
    Engine e;
    e.Prepare(rate, s, true);
    std::vector<float> in(x);
    for (size_t i = size_t(2.0 * rate); i < in.size(); ++i) in[i] = 0.0f;
    Render r = RunEngine(e, in, nullptr, s, [](size_t) { return 128; },
                         [&](size_t pos, EngineSettings& cur) { cur.freeze = pos >= size_t(1.9 * rate); });
    std::vector<float> tail(r.l.begin() + size_t(3.0 * rate), r.l.end());
    CHECK(Rms(tail) > 0.01, "frozen buffer silent: %f", Rms(tail));
    // Without freeze the same tail decays with the input gone.
    Engine e2;
    e2.Prepare(rate, s, true);
    Render r2 = RunEngine(e2, in, nullptr, s, [](size_t) { return 128; });
    std::vector<float> tail2(r2.l.begin() + size_t(3.6 * rate), r2.l.end());
    std::vector<float> tail1(r.l.begin() + size_t(3.6 * rate), r.l.end());
    CHECK(Rms(tail1) > 2.0 * Rms(tail2), "freeze tail %f vs unfrozen %f", Rms(tail1), Rms(tail2));
  }
  // Seed gated, density at its center: no grain without a press; presses make grains.
  {
    EngineSettings s = wet;
    s.pots.density = 0.5f;
    s.pots.reverb = 0.0f;
    s.pots.feedback = 0.0f;
    s.seed_gated = true;
    Engine idle;
    idle.Prepare(rate, s, true);
    Render r0 = RunEngine(idle, x, nullptr, s, [](size_t) { return 128; });
    Engine pressed;
    pressed.Prepare(rate, s, true);
    Render r1 = RunEngine(pressed, x, nullptr, s, [](size_t) { return 128; },
                          [&](size_t pos, EngineSettings& cur) {
                            cur.seed_pressed = (pos % size_t(rate / 2)) < 512;
                          });
    const double q0 = Rms(r0.l, size_t(rate)), q1 = Rms(r1.l, size_t(rate));
    CHECK(q1 > 0.003 && q1 > 4.0 * q0, "seed presses %f vs none %f", q1, q0);
  }
  // Size at maximum: delay mode after upstream's 1.5 s transition; echoes audible.
  {
    EngineSettings s = wet;
    s.pots.size = 1.0f;
    s.pots.reverb = 0.0f;
    Engine e;
    e.Prepare(rate, s, true);
    Render r = RunEngine(e, x, nullptr, s, [](size_t) { return 128; });
    CHECK(Rms(r.l, size_t(2.5 * rate)) > 0.01, "delay mode silent: %f", Rms(r.l, size_t(2.5 * rate)));
  }
}

// --- 8b. Qualification matrix: every medium, every feature (P1 plan, B8) --------
// 48 kHz, wet only, 8 s of the guitar scenario. Time is near the newest audio:
// it is a fraction of the buffer, which is up to 4x longer in the tape media
// (Dirty Tape, mono: about 32 s), so grains reading further back would read the
// still-empty buffer, and a frozen buffer would hold silence (as on the
// hardware). Freeze engages at 4.9 s. Each render must be finite,
// bounded (peak < 2), not run away (the last second no louder than 4x the
// loudest earlier second) and audible (RMS over the render > 1e-3).

// --- 9. Tail: how long the output sounds after the input stops -----------------

// Seconds from |from| to the end of the last 50 ms window above -90 dBFS RMS
// (either channel); negative: still above at the end.
static double TailSeconds(const Render& r, size_t from, double rate) {
  const size_t w = size_t(rate * 0.05);
  const double threshold = std::pow(10.0, -90.0 / 20.0);
  double tail = 0.0;
  for (size_t i = from; i + w <= r.l.size(); i += w) {
    double acc = 0.0;
    for (size_t k = i; k < i + w; ++k) acc += std::max(double(r.l[k]) * r.l[k], double(r.r[k]) * r.r[k]);
    if (std::sqrt(acc / double(w)) > threshold) tail = double(i + w - from) / rate;
  }
  return r.l.size() - from - size_t(tail * rate) < w ? -tail : tail;
}

static void TestTail() {
  std::printf("tail after the input stops (48 kHz; seconds until below -90 dBFS RMS, of 60 s; "
              "host is told %.0f s)\n", fracture::kTailSeconds);
  const double rate = 48000.0;
  // Freeze is engaged 0.1 s before the input stops. Its case is fed 40 s first,
  // so every medium's buffer (up to 32 s in Dirty Tape) is full when it freezes.
  struct Case { const char* name; std::function<void(EngineSettings&)> set; bool freeze, decays;
                double stop = 5.0; };
  const Case cases[] = {
      {"default preset", [](EngineSettings&) {}, false, true},
      {"reverb max", [](EngineSettings& s) { s.pots.reverb = 1.0f; }, false, true},
      {"feedback 0.9", [](EngineSettings& s) { s.pots.feedback = 0.9f; }, false, true},
      {"feedback max", [](EngineSettings& s) { s.pots.feedback = 1.0f; }, false, true},
      {"fb+rev max", [](EngineSettings& s) { s.pots.feedback = 1.0f; s.pots.reverb = 1.0f; }, false, true},
      {"delay, fb 0.9", [](EngineSettings& s) { s.pots.size = 1.0f; s.pots.feedback = 0.9f; }, false, false},
      {"delay, fb max", [](EngineSettings& s) { s.pots.size = 1.0f; s.pots.feedback = 1.0f; }, false, false},
      {"freeze held", [](EngineSettings&) {}, true, false, 40.0},
  };
  const char* media[] = {"digital", "vintage", "clean", "dirty"};
  std::printf("  %-15s", "");
  for (const char* m : media) std::printf(" %8s", m);
  std::printf("\n");
  for (const Case& c : cases) {
    std::vector<float> x = Guitar(rate, c.stop + 60.0);
    for (size_t i = size_t(c.stop * rate); i < x.size(); ++i) x[i] = 0.0f;
    std::printf("  %-15s", c.name);
    for (int q = 0; q < fracture::kNumQualities; ++q) {
      EngineSettings s = GuitarDefault();
      s.quality = Quality(q);
      c.set(s);
      Engine e;
      e.Prepare(rate, s, true);
      Render r = RunEngine(e, x, nullptr, s, [](size_t) { return 512; },
                           [&](size_t pos, EngineSettings& cur) { cur.freeze = c.freeze && pos >= size_t((c.stop - 0.1) * rate); });
      const double t = TailSeconds(r, size_t(c.stop * rate), rate);
      if (t < 0) std::printf("   >%4.0f ", -t); else std::printf(" %8.1f", t);
      // Dirty Tape's input soft clip (P1B) leaves a -55 dBFS floor in silence.
      if (c.decays && Quality(q) != Quality::kDirtyTape)
        CHECK(t >= 0 && t <= fracture::kTailSeconds, "%s %s: tail %.1f s exceeds the reported %.0f s",
              c.name, media[q], t, fracture::kTailSeconds);
    }
    std::printf("\n");
  }
}

// --- 9b. Freeze: recording stops, the buffer is kept, grains go on -------------
//
// A strummed four-note chord for 40 s (a full buffer in every medium), Freeze on
// at 40 s, off at 60 s. Wet only (Mix 1, Reverb 0, Feedback 0), so the output is
// grains. After Freeze engages the input becomes a 1 kHz probe (run A) or silence
// (run B): if recording stops, the two runs are identical until Freeze is
// released, and the probe appears only afterwards.

static std::vector<float> Chord(double rate, double seconds) {
  std::vector<float> x(size_t(rate * seconds));
  const double notes[] = {110.0, 164.81, 220.0, 277.18};  // A2 E3 A3 C#4
  for (size_t i = 0; i < x.size(); ++i) {
    const double t = double(i) / rate;
    const double env = std::exp(-std::fmod(t, 2.0) * 0.8);  // strummed every 2 s
    double v = 0.0;
    for (double f : notes) v += std::sin(2.0 * M_PI * f * t);
    x[i] = float(0.12 * env * v);
  }
  return x;
}

// Fluctuation of the frozen texture: standard deviation, in dB, of the RMS of
// 50 ms windows over [from, to). Low = smooth; high = intermittent grains.
static double Fluctuation(const std::vector<float>& y, size_t from, size_t to, double rate) {
  const size_t w = size_t(0.05 * rate);
  std::vector<double> db;
  for (size_t i = from; i + w <= to; i += w) {
    double acc = 0.0;
    for (size_t j = i; j < i + w; ++j) acc += double(y[j]) * y[j];
    db.push_back(10.0 * std::log10(acc / double(w) + 1e-12));
  }
  double mean = 0.0, var = 0.0;
  for (double d : db) mean += d;
  mean /= double(db.size());
  for (double d : db) var += (d - mean) * (d - mean);
  return std::sqrt(var / double(db.size()));
}

static double Db(double x) { return 20.0 * std::log10(x + 1e-12); }

static void TestFreeze() {
  std::printf("freeze (48 kHz, wet only; chord for 40 s, Freeze 40-60 s, then a 1 kHz probe)\n");
  const double rate = 48000.0;
  const size_t on = size_t(40.0 * rate), off = size_t(60.0 * rate), end = size_t(75.0 * rate);
  const auto chord = Chord(rate, 75.0);
  std::vector<float> probe_in = chord, silent_in = chord;
  for (size_t i = on; i < end; ++i) {
    probe_in[i] = float(0.25 * std::sin(2.0 * M_PI * 1000.0 * double(i) / rate));
    silent_in[i] = i < off ? 0.0f : probe_in[i];
  }
  auto base = [] {
    EngineSettings s;  // Density, Time, Size, Shape as the plug-in defaults; wet only, no feedback or reverb
    s.pots.density = 0.9f; s.pots.time = 0.2f; s.pots.size = 0.55f; s.pots.shape = 0.4f;
    s.pots.feedback = 0.0f; s.pots.mix = 1.0f; s.pots.reverb = 0.0f;
    return s;
  };
  const char* media[] = {"digital", "vintage", "clean", "dirty"};
  for (int q = 0; q < fracture::kNumQualities; ++q) {
    EngineSettings s = base();
    s.quality = Quality(q);
    auto run = [&](const std::vector<float>& x, bool move_time) {
      Engine e;
      e.Prepare(rate, s, true);
      return RunEngine(e, x, nullptr, s, [](size_t) { return 256; },
                       [&](size_t pos, EngineSettings& cur) {
                         cur.freeze = pos >= on && pos < off;
                         if (move_time && pos >= size_t(50.0 * rate) && pos < off) cur.pots.time = 0.6f;
                       });
    };
    const Render a = run(probe_in, false), b = run(silent_in, false), c = run(silent_in, true);
    // Recording stops: the probe changes nothing while frozen.
    size_t first = off;
    for (size_t i = on; i < off; ++i)
      if (a.l[i] != b.l[i] || a.r[i] != b.r[i]) { first = i; break; }
    const bool kept = first == off;
    // Grains go on: the frozen texture's level, against the same span before Freeze.
    const double before = Rms(std::vector<float>(a.l.begin() + long(on - 10 * size_t(rate)), a.l.begin() + long(on)));
    const double during = Rms(std::vector<float>(a.l.begin() + long(on + 5 * size_t(rate)), a.l.begin() + long(on + 10 * size_t(rate))));
    const double late = Rms(std::vector<float>(a.l.begin() + long(off - 5 * size_t(rate)), a.l.begin() + long(off)));
    // Controls apply while frozen: TIME moved at 50 s changes the output from then on.
    size_t moved = off;
    for (size_t i = on; i < off; ++i)
      if (b.l[i] != c.l[i]) { moved = i; break; }
    const bool follows = moved >= size_t(50.0 * rate) && moved < size_t(50.1 * rate) && Rms(std::vector<float>(c.l.begin() + long(52 * size_t(rate)), c.l.begin() + long(off))) > 1e-3;
    // Release resumes recording: the probe reaches the grains afterwards.
    const double probe_frozen = std::abs(Tone(a.l, 1000.0, rate, on + size_t(rate), off)) / 0.25;
    const double probe_after = std::abs(Tone(a.l, 1000.0, rate, off + 5 * size_t(rate), end)) / 0.25;
    std::printf("  %-8s probe ignored while frozen: %s; wet RMS %.1f dBFS before, %.1f (5-10 s) and %.1f (15-20 s) frozen; "
                "TIME followed: %s; 1 kHz probe %.1f dB frozen, %.1f dB after release; fluctuation %.1f dB\n",
                media[q], kept ? "yes" : "NO", Db(before), Db(during), Db(late), follows ? "yes" : "NO",
                Db(probe_frozen), Db(probe_after), Fluctuation(b.l, on + 5 * size_t(rate), off, rate));
    CHECK(kept, "%s: input changed the frozen output at %.3f s", media[q], double(first) / rate);
    CHECK(during > 1e-3 && late > 1e-3, "%s: frozen texture silent", media[q]);
    CHECK(follows, "%s: frozen grains did not follow TIME (first change at %.3f s)", media[q], double(moved) / rate);
    // Dirty Tape's wow and flutter spread the probe over neighbouring frequencies,
    // so its level at exactly 1 kHz is lower: the check is the contrast.
    CHECK(Db(probe_frozen) < -60.0 && Db(probe_after) - Db(probe_frozen) > 40.0,
          "%s: probe %.1f / %.1f dB", media[q], Db(probe_frozen), Db(probe_after));
  }

  // Texture of the frozen sound for a few settings (reported, not checked):
  // fluctuation as above, after 40 s of the chord, frozen for 10 s. Windows of
  // 50 ms cannot see faster amplitude modulation (a buzz at the grain rate).
  // In brackets: the level near each of the chord's four notes (100 ms windows,
  // about 10 Hz wide), in dB: how much of the frozen sound is the chord.
  struct Look { const char* name; float density, size, shape, time_random = 0.5f; };
  const Look looks[] = {
    {"plug-in default", 0.90f, 0.55f, 0.40f},  // short, irregular grains: the level jumps
    {"slow regular", 0.25f, 0.55f, 0.40f},     // short grains with gaps
    {"long random", 0.90f, 0.75f, 0.70f},
    {"fast regular", 0.10f, 0.55f, 0.40f},
    {"long regular", 0.25f, 0.75f, 0.70f},     // long, overlapping, soft grains
    // With the Time randomizer centred, every frozen grain starts at the same
    // place in the held buffer; off centre, grains start at random places.
    {"long regular TR.70", 0.25f, 0.75f, 0.70f, 0.70f},
    {"long regular TR.85", 0.25f, 0.75f, 0.70f, 0.85f},
  };
  const double partials[] = {110.0, 164.81, 220.0, 277.18};
  const size_t fill = on, stop = on + size_t(10.0 * rate);
  const std::vector<float> fill_in(chord.begin(), chord.begin() + long(stop));
  for (const Look& k : looks) {
    std::printf("  texture %-19s", k.name);
    for (int q = 0; q < fracture::kNumQualities; ++q) {
      EngineSettings s = base();
      s.quality = Quality(q);
      s.pots.density = k.density; s.pots.size = k.size; s.pots.shape = k.shape;
      s.pots.time_random = k.time_random;
      std::vector<float> x = fill_in;
      for (size_t i = fill; i < x.size(); ++i) x[i] = 0.0f;
      Engine e;
      e.Prepare(rate, s, true);
      const Render r = RunEngine(e, x, nullptr, s, [](size_t) { return 256; },
                                 [&](size_t pos, EngineSettings& cur) { cur.freeze = pos >= fill; });
      const size_t from = fill + size_t(2.0 * rate);
      std::printf("  %s %5.1f dB %5.1f dBFS [", media[q], Fluctuation(r.l, from, stop, rate),
                  Db(Rms(std::vector<float>(r.l.begin() + long(from), r.l.end()))));
      for (double f : partials) {  // energy near f, 100 ms windows (about 10 Hz wide)
        const size_t w = size_t(0.1 * rate);
        double acc = 0.0, n = 0.0;
        for (size_t i = from; i + w <= stop; i += w, n += 1.0) acc += std::norm(Tone(r.l, f, rate, i, i + w));
        std::printf(" %.0f", 10.0 * std::log10(acc / n + 1e-24));
      }
      std::printf(" ]");
    }
    std::printf("\n");
  }
}

// --- 9c. Factory presets: musical qualification ---------------------------------
//
// Every preset of factory_presets.h, rendered through the engine as recalled.
// Pass criteria, written on 2026-12-13 before any tuning run. Two were changed
// after the first run, when Fracture itself (the approved P0 sound) failed the
// absolute silence floor and Dirty Tape with Fracture's pots failed the -70 dB
// floor; the first versions, the numbers and the reasons are in docs/PRESETS.md.
constexpr double kPresetLevelWindowDb = 4.0;   // loudness within +-4 dB of Fracture's
constexpr double kPresetPeakMax = 1.0;         // no sample above 0 dBFS (input peaks at -6)
constexpr double kPresetSilenceDb = -20.0;     // every 1 s window: output at least input - 20 dB
                                               // (was: above -50 dBFS)
constexpr double kPresetTailDb = -70.0;        // AC level 38-40 s after the input stops,
constexpr double kPresetIdleDb = -70.0;        // and with silence in, 30-40 s; or the medium's
                                               // own floor + 3 dB, Fracture's pots in the same
                                               // medium (was: -70 dB for every medium)
constexpr double kPresetOctaveDb = -12.0;      // octave presets: octave vs fundamental
constexpr double kResonanceCombMin = 0.25;
constexpr double kPresetWetOnsetMax = 1.0, kPresetDevelopedMax = 4.0;  // seconds, intermittent plucks     // Resonance's comb, a guard set after measuring 0.41
constexpr double kSuspensionFluctuationDb = 4.0, kSuspensionLevelDb = -40.0,
                 kSuspensionNoteSpreadDb = 6.0;

// Plucked strings (Karplus-Strong) from a private generator, peaking at -6 dBFS.
struct Pluck { double at, f, length; };
static std::vector<float> RenderPlucks(double rate, double seconds, const std::vector<Pluck>& plucks) {
  std::vector<double> y(size_t(rate * seconds), 0.0);
  uint32_t lcg = 777u;
  for (const Pluck& p : plucks) {
    const size_t n = size_t(rate / p.f), start = size_t(p.at * rate);
    std::vector<double> line(n);
    double lp = 0.0;
    for (auto& v : line) {
      lcg = lcg * 1664525u + 1013904223u;
      lp += 0.5 * ((double(lcg >> 8) / 16777216.0 - 0.5) - lp);  // a soft pick
      v = lp;
    }
    const size_t length = std::min(y.size() - std::min(y.size(), start), size_t(p.length * rate));
    for (size_t i = 0, j = 0; i < length; ++i) {
      const size_t next = (j + 1) % n;
      const double out = line[j];
      line[j] = 0.996 * 0.5 * (line[j] + line[next]);
      j = next;
      y[start + i] += out;
    }
  }
  double peak = 0.0;
  for (double v : y) peak = std::max(peak, std::abs(v));
  std::vector<float> out(y.size());
  for (size_t i = 0; i < y.size(); ++i) out[i] = float(0.5 * y[i] / peak);
  return out;
}

// A guitar-like phrase at 48 kHz: 8 s of single notes every 0.5 s, 8 s of
// three-note chords strummed every 2 s, a note held 4 s.
static std::vector<float> GuitarPhrase(double rate, double seconds) {
  std::vector<Pluck> plucks;
  const double melody[] = {82.41, 110.0, 146.83, 196.0, 246.94, 196.0, 146.83, 110.0};
  for (int i = 0; i < 16; ++i) plucks.push_back({0.5 * i, melody[i % 8] * (i >= 8 ? 2.0 : 1.0), 2.0});
  const double chords[4][3] = {{110.0, 164.81, 220.0}, {98.0, 146.83, 196.0},
                               {130.81, 196.0, 261.63}, {82.41, 123.47, 164.81}};
  for (int c = 0; c < 4; ++c)
    for (int k = 0; k < 3; ++k) plucks.push_back({8.0 + 2.0 * c + 0.02 * k, chords[c][k], 2.0});
  plucks.push_back({16.0, 196.0, 4.0});
  return RenderPlucks(rate, seconds, plucks);
}

// Intermittent playing: groups of one to three notes 0.3 s apart, each ringing
// 1.2 s, separated by silences of 2 to 4.5 s, from 0.5 s to about 30 s.
static std::vector<float> IntermittentPlucks(double rate, double seconds) {
  std::vector<Pluck> plucks;
  const double melody[] = {110.0, 146.83, 196.0, 164.81, 220.0, 130.81, 246.94, 98.0};
  const int group[] = {2, 1, 3, 2, 1};
  const double gap[] = {3.0, 2.0, 4.5, 2.5, 3.5};
  int k = 0;
  for (double t = 0.5; t < 30.0; t += gap[k % 5], ++k)
    for (int i = 0; i < group[k % 5]; ++i) plucks.push_back({t + 0.3 * i, melody[(k + i) % 8], 1.2});
  return RenderPlucks(rate, seconds, plucks);
}

// Loudness: ITU-R BS.1770 K-weighting at 48 kHz, both channels, ungated, in LUFS.
static double Loudness(const Render& r, size_t from, size_t to) {
  double acc = 0.0;
  for (const auto* ch : {&r.l, &r.r}) {
    double x1 = 0, x2 = 0, y1 = 0, y2 = 0, z1 = 0, z2 = 0;
    for (size_t i = 0; i < to; ++i) {
      const double x = (*ch)[i];
      const double y = 1.53512485958697 * x - 2.69169618940638 * x1 + 1.19839281085285 * x2
                       + 1.69065929318241 * y1 - 0.73248077421585 * y2;
      const double z = y - 2.0 * y1 + y2 + 1.99004745483398 * z1 - 0.99007225036621 * z2;
      x2 = x1; x1 = x; y2 = y1; y1 = y; z2 = z1; z1 = z;
      if (i >= from) acc += z * z;
    }
  }
  return -0.691 + 10.0 * std::log10(acc / double(to - from) + 1e-20);
}

static double AcDb(const std::vector<float>& x, size_t from, size_t to) {
  double mean = 0.0, acc = 0.0;
  for (size_t i = from; i < to; ++i) mean += x[i];
  mean /= double(to - from);
  for (size_t i = from; i < to; ++i) acc += (x[i] - mean) * (x[i] - mean);
  return 10.0 * std::log10(acc / double(to - from) + 1e-24);
}

static const char* const kQualityNames[] = {"Digital", "Vintage Digital", "Clean Tape", "Dirty Tape"};

static EngineSettings PresetSettings(const fracture::FactoryPreset& p) {
  EngineSettings s;
  s.pots = p.pots;
  s.quality = p.quality;
  s.seed_gated = p.seed_gated;
  return s;  // Freeze, Seed, Bypass and AUTO GAIN off, as on recall
}

static Render RunPreset(const EngineSettings& s, const std::vector<float>& x,
                        const std::function<void(size_t, EngineSettings&)>& automate = {}) {
  Engine e;
  e.Prepare(48000.0, s, true);
  return RunEngine(e, x, nullptr, s, [](size_t) { return 256; }, automate);
}

// Level near f: 100 ms windows (about 10 Hz wide), dB.
static double NearDb(const std::vector<float>& y, double f, double rate, size_t from, size_t to) {
  const size_t w = size_t(0.1 * rate);
  double acc = 0.0, n = 0.0;
  for (size_t i = from; i + w <= to; i += w, n += 1.0) acc += std::norm(Tone(y, f, rate, i, i + w));
  return 10.0 * std::log10(acc / n + 1e-24);
}

static void TestFactoryPresets() {
  using fracture::kFactoryPresets;
  const double rate = 48000.0;
  std::printf("factory presets (48 kHz, guitar-like phrase peaking at -6 dBFS for 20 s, then silence)\n");

  // Table invariants: ids unique, values legal, the octave pots exact, Fracture
  // the approved P0 defaults (the plug-in tests check the parameter layout too).
  const float p0[] = {0.90f, 0.20f, 0.55f, 0.40f, 0.50f, 0.50f, 0.50f, 0.50f, 0.50f, 0.30f, 0.60f, 0.30f};
  const auto& f0 = kFactoryPresets[0].pots;
  const float f0v[] = {f0.density, f0.time, f0.size, f0.shape, f0.pitch, f0.time_random, f0.size_random,
                       f0.shape_random, f0.pitch_random, f0.feedback, f0.mix, f0.reverb};
  CHECK(std::memcmp(p0, f0v, sizeof p0) == 0 && kFactoryPresets[0].quality == Quality::kDigital &&
        !kFactoryPresets[0].seed_gated, "Fracture is not the P0 default");
  for (size_t i = 0; i < kFactoryPresets.size(); ++i) {
    const auto& p = kFactoryPresets[i].pots;
    for (float v : {p.density, p.time, p.size, p.shape, p.pitch, p.time_random, p.size_random,
                    p.shape_random, p.pitch_random, p.feedback, p.mix, p.reverb})
      CHECK(v >= 0.0f && v <= 1.0f, "%s: value out of range", kFactoryPresets[i].id);
    for (size_t j = 0; j < i; ++j)
      CHECK(std::strcmp(kFactoryPresets[i].id, kFactoryPresets[j].id) != 0 &&
            std::memcmp(&kFactoryPresets[i].pots, &kFactoryPresets[j].pots, sizeof(p)) != 0,
            "%s and %s collide", kFactoryPresets[i].id, kFactoryPresets[j].id);
  }
  CHECK(fracture::ApplyPotLaw(fracture::PotLaw::kDetune, 0.93f) == 12.0f &&
        fracture::ApplyPotLaw(fracture::PotLaw::kDetune, 0.07f) == -12.0f, "octave pot positions");

  const double play = 20.0;
  const size_t stop = size_t(play * rate), end = size_t((play + 40.0) * rate);
  std::vector<float> phrase = GuitarPhrase(rate, play + 40.0);
  const std::vector<float> silence(size_t(40.0 * rate), 0.0f);
  // Each medium's own floor: Fracture's pots in that medium, after the phrase and
  // with silence in. (Dirty Tape's input soft clip leaves a DC offset in the
  // buffer, which grains replay as low-level sound.)
  double tail_floor[fracture::kNumQualities], idle_floor[fracture::kNumQualities];
  for (int q = 0; q < fracture::kNumQualities; ++q) {
    EngineSettings s = PresetSettings(kFactoryPresets[0]);
    s.quality = Quality(q);
    const Render r = RunPreset(s, phrase), idle = RunPreset(s, silence);
    tail_floor[q] = std::max(AcDb(r.l, stop + size_t(38 * rate), end), AcDb(r.r, stop + size_t(38 * rate), end));
    idle_floor[q] = std::max(AcDb(idle.l, size_t(30 * rate), idle.l.size()), AcDb(idle.r, size_t(30 * rate), idle.r.size()));
    std::printf("  medium floor %-15s (Fracture's pots): tail 38-40 s %6.1f dB, idle %6.1f dB\n",
                kQualityNames[q], tail_floor[q], idle_floor[q]);
  }
  double reference = 0.0;
  for (const auto& preset : kFactoryPresets) {
    const EngineSettings s = PresetSettings(preset);
    const Render r = RunPreset(s, phrase);
    float peak = 0.0f;
    const bool finite = AllFinite(r, &peak);
    const double loud = Loudness(r, size_t(rate), stop);
    if (&preset == &kFactoryPresets[0]) reference = loud;
    double quietest = 100.0;  // output against input, the worst 1 s window
    for (size_t i = size_t(rate); i + size_t(rate) <= stop; i += size_t(rate / 2))
      quietest = std::min(quietest, AcDb(r.l, i, i + size_t(rate)) - AcDb(phrase, i, i + size_t(rate)));
    const double tail = std::max(AcDb(r.l, stop + size_t(38 * rate), end), AcDb(r.r, stop + size_t(38 * rate), end));
    const double tail10 = AcDb(r.l, stop + size_t(10 * rate), stop + size_t(12 * rate));
    const Render idle = RunPreset(s, silence);
    const double idle_db = std::max(AcDb(idle.l, size_t(30 * rate), idle.l.size()),
                                    AcDb(idle.r, size_t(30 * rate), idle.r.size()));
    std::printf("  %-16s %-15s loudness %6.1f LUFS (%+5.1f dB), peak %5.1f dBFS, worst 1 s vs input %+5.1f dB, "
                "tail at 10 s %6.1f / 38-40 s %6.1f dB, idle %6.1f dB\n",
                preset.name, kQualityNames[int(preset.quality)], loud, loud - reference, Db(peak), quietest,
                tail10, tail, idle_db);
    CHECK(finite, "%s: non-finite output", preset.id);
    CHECK(std::abs(loud - reference) <= kPresetLevelWindowDb, "%s: loudness %+.1f dB from Fracture",
          preset.id, loud - reference);
    CHECK(peak <= kPresetPeakMax, "%s: peak %.1f dBFS", preset.id, Db(peak));
    const int q = int(preset.quality);
    CHECK(quietest >= kPresetSilenceDb, "%s: output %.1f dB under the input", preset.id, quietest);
    CHECK(tail <= std::max(kPresetTailDb, tail_floor[q] + 3.0) && tail <= tail10 + 1.0,
          "%s: tail %.1f dB at 38-40 s", preset.id, tail);
    CHECK(idle_db <= std::max(kPresetIdleDb, idle_floor[q] + 3.0), "%s: sound with silence in (%.1f dB)",
          preset.id, idle_db);
  }

  // Delay presets: repeats of a 20 ms 1 kHz burst, wet only, no reverb or
  // feedback; peaks of the 10 ms envelope. (A one-sample click is no use here: it
  // comes out as a strong pulse about 256 core samples late at every setting.)
  for (const auto& preset : kFactoryPresets) {
    if (preset.pots.size < 0.99f) continue;
    EngineSettings s = PresetSettings(preset);
    s.pots.mix = 1.0f; s.pots.reverb = 0.0f; s.pots.time_random = 0.5f; s.pots.feedback = 0.0f;
    // The burst comes 3 s after recall: the delay time glides to its setting
    // first (at 1 s no repeat is there yet).
    std::vector<float> x(size_t(6.0 * rate), 0.0f);
    for (size_t i = 0; i < size_t(0.02 * rate); ++i)
      x[size_t(3.0 * rate) + i] = float(0.25 * std::sin(2.0 * M_PI * 1000.0 * double(i) / rate));
    Engine e;
    e.Prepare(rate, s, true);
    const Render r = RunEngine(e, x, nullptr, s, [](size_t) { return 256; });
    const size_t t0 = size_t(3.0 * rate) + size_t(e.latency()), w = size_t(0.01 * rate);
    std::vector<double> env;
    for (size_t i = t0; i + w < r.l.size(); i += w) env.push_back(AcDb(r.l, i, i + w));
    // The first repeat against the dry note at the recalled Mix: the repeat's
    // level at Mix 100 % against the burst, plus the upstream mix law (wet
    // m(2-m)1.5, dry (1-m)(1+m)0.75). 10 ms windows: about +-1 dB.
    const double burst = AcDb(x, size_t(3.0 * rate), size_t(3.0 * rate) + w);
    const double m = std::min(preset.pots.mix * 1.005, 1.0);
    double first = -300.0;
    std::printf("  %-16s repeats at", preset.name);
    for (size_t k = 1; k + 1 < env.size(); ++k)
      if (env[k] > env[k - 1] && env[k] >= env[k + 1] && env[k] > -60.0) {
        std::printf(" %.0f ms", 10.0 * double(k));
        if (first < -200.0) first = env[k];
      }
    std::printf("; first repeat %+.1f dB against the dry note\n",
                first - burst + 20.0 * std::log10((m * (2.0 - m) * 1.5) / ((1.0 - m) * (1.0 + m) * 0.75)));
  }

  // Delay presets and Seed. The editor's first press switches Seed Mode to
  // Gated, which hands the delay to the tap clock, and is not itself a tap;
  // Density then picks a fraction of the tapped interval. A recall sets Seed
  // Mode back to Continuous: the delay follows Density again. Checked: tapping
  // while playing stays safe, and a recall brings back the preset's repeats.
  // Printed only: the delay set by 2, 3 and 4 presses at Density 50 % and Time
  // 0, where it should equal the interval (docs/PRESETS.md: erratic below four
  // presses, cause not established).
  {
    auto peaks = [&](const Render& r, size_t at) {
      const size_t w = size_t(0.005 * rate);
      std::vector<int> ms;
      int last = -100;
      for (size_t i = at; i + w < at + size_t(1.9 * rate); i += w) {
        const int m = int(1000.0 * double(i - at) / rate);
        if (AcDb(r.l, i, i + w) > -60.0) { if (m - last > 5) ms.push_back(m); last = m; }
      }
      return ms;
    };
    auto presses = [&](size_t pos, EngineSettings& cur, int n, double apart, size_t recall) {
      const double t = double(pos) / rate;
      cur.seed_gated = t >= 1.0 && pos < recall;
      cur.seed_pressed = false;
      for (int k = 0; k < n; ++k) cur.seed_pressed = cur.seed_pressed || (t >= 1.0 + k * apart && t < 1.02 + k * apart);
    };
    auto bursts = [&](std::initializer_list<double> at, double len) {
      std::vector<float> x(size_t(len * rate), 0.0f);
      for (double b : at)
        for (size_t i = 0; i < size_t(0.02 * rate); ++i)
          x[size_t(b * rate) + i] = float(0.25 * std::sin(2.0 * M_PI * 1000.0 * double(i) / rate));
      return x;
    };
    auto print = [](const std::vector<int>& ms) { for (int m : ms) std::printf(" %d", m); };
    for (const auto& preset : kFactoryPresets) {
      if (preset.pots.size < 0.99f) continue;
      EngineSettings s = PresetSettings(preset);  // repeats alone: no dry, reverb, feedback or Time Random
      s.pots.mix = 1.0f; s.pots.reverb = 0.0f; s.pots.time_random = 0.5f; s.pots.feedback = 0.0f;
      const std::vector<float> x = bursts({4.0, 9.0}, 11.0);
      Engine e, plain;
      e.Prepare(rate, s, true);
      plain.Prepare(rate, s, true);
      const Render r = RunEngine(e, x, nullptr, s, [](size_t) { return 256; },
                                 [&](size_t pos, EngineSettings& cur) { presses(pos, cur, 4, 0.5, size_t(6.0 * rate)); });
      const Render ref = RunEngine(plain, x, nullptr, s, [](size_t) { return 256; }, nullptr);
      const size_t lat = size_t(e.latency());
      const std::vector<int> tapped = peaks(r, size_t(4.0 * rate) + lat), back = peaks(r, size_t(9.0 * rate) + lat),
                             own = peaks(ref, size_t(9.0 * rate) + lat);
      const Render rp = RunPreset(PresetSettings(preset), phrase,
                                  [&](size_t pos, EngineSettings& cur) { presses(pos, cur, 4, 0.5, end); });
      float peak = 0.0f;
      const bool finite = AllFinite(rp, &peak);
      double worst = 100.0;
      for (size_t i = size_t(2.0 * rate); i + size_t(rate) <= stop; i += size_t(rate / 2))
        worst = std::min(worst, AcDb(rp.l, i, i + size_t(rate)) - AcDb(phrase, i, i + size_t(rate)));
      std::printf("  %-16s 4 presses 500 ms apart: repeats at", preset.name);
      print(tapped);
      std::printf(" ms; after a recall:");
      print(back);
      std::printf(" ms (untapped:");
      print(own);
      std::printf("); tapping while playing: loudness %+.1f dB, peak %.1f dBFS, worst 1 s vs input %+.1f dB\n",
                  Loudness(rp, size_t(2.0 * rate), stop) - reference, Db(peak), worst);
      CHECK(finite && peak <= kPresetPeakMax && worst >= kPresetSilenceDb,
            "%s while tapping: peak %.1f dBFS, worst %.1f dB", preset.id, Db(peak), worst);
      CHECK(!back.empty() && !own.empty() && std::abs(back.front() - own.front()) <= 10,
            "%s: a recall does not bring the repeats back", preset.id);
    }
    const auto& stutter = *std::find_if(kFactoryPresets.begin(), kFactoryPresets.end(),
                                        [](const auto& p) { return std::strcmp(p.id, "stutter") == 0; });
    EngineSettings s = PresetSettings(stutter);
    s.pots.density = 0.5f; s.pots.shape = 0.0f; s.pots.mix = 1.0f; s.pots.reverb = 0.0f; s.pots.feedback = 0.0f;
    const std::vector<float> x = bursts({4.5}, 6.5);
    std::printf("  Stutter at Density 50 %%, Shape 0, Time 0, a burst 2.5-3.5 s after the last press: delay found (ms)\n");
    for (int n : {2, 3, 4}) {
      std::printf("    %d presses:", n);
      for (double apart : {0.25, 0.5, 1.0}) {
        Engine e;
        e.Prepare(rate, s, true);
        const Render r = RunEngine(e, x, nullptr, s, [](size_t) { return 256; },
                                   [&](size_t pos, EngineSettings& cur) { presses(pos, cur, n, apart, x.size()); });
        std::printf("  %.0f ms apart ->", 1000.0 * apart);
        print(peaks(r, size_t(4.5 * rate) + size_t(e.latency())));
      }
      std::printf("\n");
    }
  }

  // Octave presets: a 220 Hz tone in; the octave against the fundamental.
  for (const char* id : {"celestial", "displacement"}) {
    const auto& preset = *std::find_if(kFactoryPresets.begin(), kFactoryPresets.end(),
                                       [&](const auto& p) { return std::strcmp(p.id, id) == 0; });
    std::vector<float> tone(size_t(12.0 * rate));
    for (size_t i = 0; i < tone.size(); ++i) tone[i] = float(0.25 * std::sin(2.0 * M_PI * 220.0 * double(i) / rate));
    const Render r = RunPreset(PresetSettings(preset), tone);
    const double octave = std::strcmp(id, "celestial") == 0 ? 440.0 : 110.0;
    const double fund = NearDb(r.l, 220.0, rate, size_t(4 * rate), tone.size());
    const double oct = NearDb(r.l, octave, rate, size_t(4 * rate), tone.size());
    std::printf("  %-16s 220 Hz in: %.0f Hz at %+.1f dB against 220 Hz\n", preset.name, octave, oct - fund);
    CHECK(oct - fund >= kPresetOctaveDb, "%s: octave %.1f dB", id, oct - fund);
  }

  // Resonance: how long a 20 ms burst rings (to 40 dB under its peak), and its
  // comb. Long reversed grains started every T sum the input at times 2T apart,
  // a comb at 1/(2T): 65.4 Hz (C2) at Density 0. Measured as the normalized
  // autocorrelation of its output, white noise in, at that lag. A guard against
  // a change that loses the resonance, not a tuning target.
  {
    const auto& preset = *std::find_if(kFactoryPresets.begin(), kFactoryPresets.end(),
                                       [](const auto& p) { return std::strcmp(p.id, "resonance") == 0; });
    std::vector<float> x(size_t(6.0 * rate), 0.0f);
    for (size_t i = 0; i < size_t(0.02 * rate); ++i)
      x[size_t(3.0 * rate) + i] = float(0.25 * std::sin(2.0 * M_PI * 1000.0 * double(i) / rate));
    const Render r = RunPreset(PresetSettings(preset), x);
    const size_t w = size_t(0.01 * rate);
    double top = -300.0;
    size_t at = 0, last = 0;
    for (size_t i = size_t(3.0 * rate); i + w < r.l.size(); i += w)
      if (AcDb(r.l, i, i + w) > top) { top = AcDb(r.l, i, i + w); at = i; }
    for (size_t i = at; i + w < r.l.size(); i += w)
      if (AcDb(r.l, i, i + w) > top - 40.0) last = i;
    std::vector<float> noise(size_t(7.0 * rate), 0.0f);
    uint32_t lcg = 99u;
    for (size_t i = size_t(3.0 * rate); i < noise.size(); ++i) {
      lcg = lcg * 1664525u + 1013904223u;
      noise[i] = float(0.2 * (double(lcg >> 8) / 16777216.0 - 0.5));
    }
    const Render rn = RunPreset(PresetSettings(preset), noise);
    const size_t a0 = size_t(4.5 * rate), len = size_t(rate);
    auto corr = [&](size_t lag) {
      double xy = 0.0, xx = 0.0;
      for (size_t i = a0; i < a0 + len; ++i) { xy += double(rn.l[i]) * rn.l[i + lag]; xx += double(rn.l[i]) * rn.l[i]; }
      return xy / xx;
    };
    const double period = 2.0 / (130.81 * std::pow(2.0, -16.0 * double(preset.pots.density)));
    const size_t lag = size_t(std::lround(period * rate));
    double comb = -1.0;
    for (size_t l = lag - 2; l <= lag + 2; ++l) comb = std::max(comb, corr(l));
    const double ring = 1000.0 * double(last - at) / rate;
    std::printf("  %-16s a 20 ms burst rings %.0f ms; noise in: autocorrelation %.2f at %.2f ms (%.1f Hz)\n",
                preset.name, ring, comb, 1000.0 * period, 1.0 / period);
    CHECK(ring >= 200.0 && comb >= kResonanceCombMin, "Resonance: ring %.0f ms, autocorrelation %.2f", ring, comb);
  }

  // Suspension as recalled, in all four media: 40 s of a chord, then Freeze.
  {
    const auto& preset = *std::find_if(kFactoryPresets.begin(), kFactoryPresets.end(),
                                       [](const auto& p) { return std::strcmp(p.id, "suspension") == 0; });
    const size_t on = size_t(40.0 * rate), off = size_t(60.0 * rate);
    std::vector<float> chord = Chord(rate, 60.0);
    for (size_t i = on; i < chord.size(); ++i) chord[i] = 0.0f;
    const double notes[] = {110.0, 164.81, 220.0, 277.18};
    for (int q = 0; q < fracture::kNumQualities; ++q) {
      EngineSettings s = PresetSettings(preset);
      s.quality = Quality(q);
      const Render r = RunPreset(s, chord, [&](size_t pos, EngineSettings& cur) { cur.freeze = pos >= on; });
      const size_t from = on + size_t(5.0 * rate);
      const double fluct = Fluctuation(r.l, from, off, rate);
      const double level = Db(Rms(std::vector<float>(r.l.begin() + long(from), r.l.begin() + long(off))));
      const double before = Db(Rms(std::vector<float>(r.l.begin() + long(on - 10 * size_t(rate)), r.l.begin() + long(on))));
      double lo = 0.0, hi = -200.0;
      std::printf("  Suspension %-15s frozen: fluctuation %.1f dB, level %.1f dBFS (%.1f before Freeze), notes [",
                  kQualityNames[q], fluct, level, before);
      for (double f : notes) {
        const double d = NearDb(r.l, f, rate, from, off);
        lo = std::min(lo, d); hi = std::max(hi, d);
        std::printf(" %.0f", d);
      }
      std::printf(" ]\n");
      CHECK(fluct <= kSuspensionFluctuationDb && level >= kSuspensionLevelDb && hi - lo <= kSuspensionNoteSpreadDb,
            "Suspension %s: fluctuation %.1f, level %.1f, note spread %.1f", kQualityNames[q], fluct, level, hi - lo);
    }
  }

  // Cycling through all ten while playing: a recall every 2 s, one engine.
  {
    EngineSettings s = PresetSettings(kFactoryPresets[0]);
    const Render r = RunPreset(s, phrase, [&](size_t pos, EngineSettings& cur) {
      cur = PresetSettings(kFactoryPresets[(pos / size_t(2.0 * rate)) % kFactoryPresets.size()]);
    });
    float peak = 0.0f;
    const bool finite = AllFinite(r, &peak);
    std::printf("  cycling all ten every 2 s: finite %s, peak %.1f dBFS\n", finite ? "yes" : "NO", Db(peak));
    CHECK(finite && peak <= kPresetPeakMax, "cycling presets: peak %.1f dBFS", Db(peak));
  }
}

// --- 10. Seed under automation: determinism and tap tempo ----------------------

// Wet onset on intermittent plucks: a fresh instance, Mix 1 and Reverb 0, so only
// the grains or delay taps are heard. First: the first 20 ms window above
// -45 dBFS (AC, either channel) after the first pluck at 0.5 s. Developed: the end
// of the first 2 s window (0.25 s steps) whose level is within 3 dB of the level
// over 20-30 s of playing. Fragmentation: the spread (standard deviation, dB) of
// 10 ms levels over 20-30 s, counting windows above -70 dBFS.
struct WetOnset { double first_s, developed_s, level_db, spread_db; };
static WetOnset MeasureWetOnset(EngineSettings s, const std::vector<float>& x) {
  const double rate = 48000.0;
  s.pots.mix = 1.0f;
  s.pots.reverb = 0.0f;
  const Render r = RunPreset(s, x);
  auto level = [&](size_t from, size_t to) { return std::max(AcDb(r.l, from, to), AcDb(r.r, from, to)); };
  const size_t w = size_t(0.02 * rate), first_pluck = size_t(0.5 * rate);
  const size_t a = size_t(20.0 * rate), b = size_t(30.0 * rate);
  WetOnset o{-1.0, -1.0, level(a, b), 0.0};
  for (size_t i = first_pluck; i + w <= b; i += w)
    if (level(i, i + w) > -45.0) { o.first_s = double(i - first_pluck) / rate; break; }
  const size_t win = size_t(2.0 * rate), hop = size_t(0.25 * rate);
  for (size_t i = first_pluck; i + win <= b; i += hop)
    if (level(i, i + win) >= o.level_db - 3.0) { o.developed_s = double(i + win - first_pluck) / rate; break; }
  double sum = 0.0, sum2 = 0.0, n = 0.0;
  for (size_t i = a; i + w / 2 <= b; i += w / 2) {
    const double d = level(i, i + w / 2);
    if (d > -70.0) { sum += d; sum2 += d * d; n += 1.0; }
  }
  if (n > 1.0) o.spread_db = std::sqrt(std::max(0.0, sum2 / n - (sum / n) * (sum / n)));
  return o;
}

static void TestPresetOnset() {
  std::printf("preset wet onset (intermittent plucks, fresh instance, Mix 1, Reverb 0): "
              "first audible (> -45 dBFS) / developed (2 s window within 3 dB of the 20-30 s level), seconds after the first pluck\n");
  const std::vector<float> x = IntermittentPlucks(48000.0, 34.0);
  for (const auto& p : fracture::kFactoryPresets) {
    const WetOnset o = MeasureWetOnset(PresetSettings(p), x);
    std::printf("  %-16s %-15s first %6.2f  developed %6.2f  level %6.1f dBFS  spread %4.1f dB\n", p.name,
                kQualityNames[int(p.quality)], o.first_s, o.developed_s, o.level_db, o.spread_db);
    // Shatter and Degraded Memory were revised for a late wet onset (7.8 and
    // 13.5 s before); guards set after measuring 0.22 and 0.52 s.
    if (std::strcmp(p.id, "shatter") == 0 || std::strcmp(p.id, "degraded-memory") == 0)
      CHECK(o.first_s >= 0.0 && o.first_s <= kPresetWetOnsetMax && o.developed_s >= 0.0 &&
            o.developed_s <= kPresetDevelopedMax, "%s: wet onset %.2f s, developed %.2f s", p.id, o.first_s,
            o.developed_s);
  }
}

static void TestSeedAutomation() {
  std::printf("seed under automation (48 kHz; presses every 0.5 s, held 20 ms)\n");
  const double rate = 48000.0;
  const auto x = Guitar(rate, 6.0);
  const size_t period = size_t(rate / 2), held = 960;
  struct Mode { const char* name; bool delay, gated; };
  for (const Mode& m : {Mode{"granular, gated (momentary grains)", false, true},
                        Mode{"granular, continuous", false, false},
                        Mode{"delay, taps (tap tempo)", true, true}}) {
    EngineSettings s = GuitarDefault();
    s.seed_gated = m.gated;
    if (m.delay) s.pots.size = 1.0f;
    auto press = [&](size_t pos, EngineSettings& cur) { cur.seed_pressed = pos % period < held; };
    auto render = [&](int block, Engine* reuse) {
      Engine fresh;
      Engine& e = reuse ? *reuse : fresh;
      e.Prepare(rate, s, true);
      return RunEngine(e, x, nullptr, s, [=](size_t) { return block; }, press);
    };
    const Render a = render(64, nullptr);
    const bool same_run = render(64, nullptr).l == a.l;
    const bool aligned = render(48, nullptr).l == a.l;   // 48 and 64 both divide the press times
    const bool coarse = render(1024, nullptr).l == a.l;  // presses land up to 1023 frames late
    Engine reused;
    render(64, &reused);
    const bool reprepared = render(64, &reused).l == a.l;
    std::printf("  %-36s again: %s; 48-frame blocks: %s; 1024-frame blocks: %s; after a second prepare: %s\n",
                m.name, same_run ? "identical" : "DIFFERS", aligned ? "identical" : "DIFFERS",
                coarse ? "identical" : "differs", reprepared ? "identical" : "differs");
    CHECK(same_run && aligned && reprepared, "%s: not deterministic", m.name);
  }
}

static void TestQualificationMatrix() {
  std::printf("qualification: 4 media x granular, reverse, delay, freeze, seed gated, "
              "randomizers min/max, AUTO GAIN (48 kHz, wet; RMS dBFS of the last 8 s)\n");
  const double rate = 48000.0;
  struct Case {
    const char* name;
    std::function<void(EngineSettings&)> set;
    std::function<void(size_t, EngineSettings&)> automate;
    bool stop_input;  // input silenced after 5 s
    double seconds = 8.0;
  };
  const size_t press = size_t(rate / 2);
  const Case cases[] = {
      {"granular", [](EngineSettings&) {}, {}, false},
      {"reverse", [](EngineSettings& s) { s.pots.size = 0.05f; }, {}, false},
      {"delay", [](EngineSettings& s) { s.pots.size = 1.0f; }, {}, false},
      {"freeze", [](EngineSettings&) {},
       [=](size_t pos, EngineSettings& cur) { cur.freeze = pos >= size_t(4.9 * rate); }, true},
      {"seed gated", [](EngineSettings& s) { s.pots.density = 0.5f; s.seed_gated = true; },
       [=](size_t pos, EngineSettings& cur) { cur.seed_pressed = pos % press < 512; }, false},
      {"random min", [](EngineSettings& s) {
         s.pots.time_random = s.pots.size_random = s.pots.shape_random = s.pots.pitch_random = 0.0f; },
       {}, false},
      // Grains then read anywhere in the buffer, which takes 32 s to fill in
      // Dirty Tape (mono): after 8 s, 5 of 40 seeds read only silence.
      {"random max", [](EngineSettings& s) {
         s.pots.time_random = s.pots.size_random = s.pots.shape_random = s.pots.pitch_random = 1.0f; },
       {}, false, 40.0},
      {"auto gain", [](EngineSettings& s) { s.auto_gain = true; }, {}, false},
  };
  const char* media[] = {"digital", "vintage", "clean", "dirty"};
  std::printf("  %-11s", "");
  for (const char* m : media) std::printf(" %8s", m);
  std::printf("\n");
  for (const Case& c : cases) {
    std::printf("  %-11s", c.name);
    for (int q = 0; q < fracture::kNumQualities; ++q) {
      EngineSettings s = GuitarDefault();
      s.quality = Quality(q);
      s.pots.mix = 1.0f;
      s.pots.time = 0.02f;
      c.set(s);
      std::vector<float> in = Guitar(rate, c.seconds);
      if (c.stop_input)
        for (size_t i = size_t(5.0 * rate); i < in.size(); ++i) in[i] = 0.0f;
      Engine e;
      e.Prepare(rate, s, true);
      Render r = RunEngine(e, in, nullptr, s, [](size_t k) { return int(32 + k % 480); }, c.automate);
      float peak = 0.0f;
      const bool finite = AllFinite(r, &peak);
      double loudest = 0.0, last = 0.0;
      for (size_t sec = 0; sec + size_t(rate) <= r.l.size(); sec += size_t(rate)) {
        const std::vector<float> w(r.l.begin() + long(sec), r.l.begin() + long(sec + size_t(rate)));
        last = Rms(w);
        if (sec + 2 * size_t(rate) <= r.l.size()) loudest = std::max(loudest, last);
      }
      const double rms = Rms(r.l, r.l.size() - size_t(8.0 * rate));
      std::printf(" %8.1f", 20.0 * std::log10(rms + 1e-12));
      CHECK(finite, "%s %s: non-finite output", c.name, media[q]);
      CHECK(peak < 2.0f, "%s %s: peak %f", c.name, media[q], peak);
      CHECK(last <= 4.0 * loudest, "%s %s: runaway, last second %f vs %f", c.name, media[q], last, loudest);
      CHECK(rms > 1e-3, "%s %s: silent (%f)", c.name, media[q], rms);
      CHECK(!c.stop_input || last > 1e-3, "%s %s: frozen buffer silent after the input stopped (%f)",
            c.name, media[q], last);
      CHECK(e.fifo_errors() == 0, "%s %s: fifo errors", c.name, media[q]);
    }
    std::printf("\n");
  }
}

// --- 9. Quality change waits for unfreeze --------------------------------------

static void TestDeferredQualityChange() {
  std::printf("quality change deferred while frozen, applied after\n");
  const double rate = 48000.0;
  EngineSettings s = GuitarDefault();
  Engine e;
  e.Prepare(rate, s, true);
  auto x = Guitar(rate, 0.5);
  std::vector<float> l(256), r(256);
  s.freeze = true;
  s.quality = Quality::kVintageDigital;
  for (int i = 0; i < 100; ++i) e.Process(&x[size_t(i) * 256 % (x.size() - 256)], nullptr, l.data(), r.data(), 256, s);
  CHECK(e.active_quality() == Quality::kDigital, "switched while frozen");
  CHECK(e.config_pending(), "pending not reported");
  s.freeze = false;
  for (int i = 0; i < 20; ++i) e.Process(x.data(), nullptr, l.data(), r.data(), 256, s);
  CHECK(e.active_quality() == Quality::kVintageDigital, "not applied after unfreeze");
  CHECK(!e.config_pending(), "still pending");
  CHECK(e.fifo_errors() == 0, "fifo errors after switch");
}

// --- P3. Interface calibration and output trim ---------------------------------
// input_gain scales the host input before the rate bridge and the input stage;
// output_gain scales the wet term only; bypass stays the raw input. At 1 both
// leave the signal unchanged (P0 reference digests, p0_reference).

static void TestGainRamp() {
  std::printf("gain ramp\n");
  fracture::GainRamp g;
  g.Prepare(48000.0, 0.05);
  g.Snap(1.0f);
  CHECK(g.Next(1.0f) == 1.0f, "rest value not exactly 1");
  float prev = 1.0f;
  bool monotonic = true;
  int n = 1;
  for (float v = g.Next(4.0f); v != 4.0f && n < 10000; v = g.Next(4.0f), ++n) {
    monotonic = monotonic && v > prev;
    prev = v;
  }
  CHECK(monotonic, "ramp not monotonic");
  CHECK(n == 2400, "ramp reached its target after %d samples, want 2400 (50 ms)", n);
  CHECK(g.Next(4.0f) == 4.0f, "not exactly at the target after the ramp");
}

static void TestCalibrationAndTrim() {
  std::printf("calibration and output trim\n");
  const double rate = 48000.0;
  const auto x = Guitar(rate, 1.0);
  std::vector<float> xr(x.size());
  for (size_t i = 0; i < x.size(); ++i) xr[i] = 0.7f * x[(i + 97) % x.size()];
  auto block = [](size_t) { return 64; };
  const float gains[] = {std::pow(10.0f, (24.0f - 12.0f) / 20.0f),
                         std::pow(10.0f, (-10.0f - 12.0f) / 20.0f)};

  // 1. The gain is the calibration point: x * g with unit input gain renders
  // exactly as x with input gain g, for every medium, AUTO GAIN and layout.
  int cases = 0, same = 0;
  for (int qi = 0; qi < fracture::kNumQualities; ++qi)
    for (bool auto_gain : {false, true})
      for (bool stereo : {false, true})
        for (float g : gains) {
          EngineSettings s = GuitarDefault();
          s.quality = static_cast<Quality>(qi);
          s.auto_gain = auto_gain;
          s.output_gain = 1.0f / g;
          std::vector<float> gl(x.size()), gr(x.size());
          for (size_t i = 0; i < x.size(); ++i) { gl[i] = x[i] * g; gr[i] = xr[i] * g; }
          Engine a, b;
          EngineSettings sa = s, sb = s;
          sb.input_gain = g;
          a.Prepare(rate, sa, !stereo);
          b.Prepare(rate, sb, !stereo);
          const Render ra = RunEngine(a, gl, stereo ? &gr : nullptr, sa, block);
          const Render rb = RunEngine(b, x, stereo ? &xr : nullptr, sb, block);
          ++cases;
          same += ra.l == rb.l && ra.r == rb.r;
          CHECK(ra.l == rb.l && ra.r == rb.r, "q%d auto %d stereo %d g %.3f: calibration is not at the input",
                qi, auto_gain, stereo, g);
        }
  std::printf("  input point: %d of %d renders identical\n", same, cases);

  // 2. Bypass is the raw delayed input whatever the gains.
  {
    EngineSettings s = GuitarDefault();
    s.bypass = true;
    s.input_gain = 3.0f;
    s.output_gain = 0.1f;
    Engine e;
    e.Prepare(rate, s, true);
    const Render r = RunEngine(e, x, nullptr, s, block);
    const int lat = e.latency();
    bool exact = true;
    for (size_t i = size_t(lat); i < x.size(); ++i)
      exact = exact && r.l[i] == x[i - size_t(lat)] && r.r[i] == x[i - size_t(lat)];
    CHECK(exact, "bypass is not the raw delayed input with calibration and trim set");
  }

  // 3. Output trim scales the wet term by its gain.
  for (int qi = 0; qi < fracture::kNumQualities; ++qi) {
    EngineSettings s = GuitarDefault();
    s.quality = static_cast<Quality>(qi);
    EngineSettings t = s;
    t.output_gain = std::pow(10.0f, 6.0f / 20.0f);
    Engine a, b;
    a.Prepare(rate, s, true);
    b.Prepare(rate, t, true);
    const Render ra = RunEngine(a, x, nullptr, s, block);
    const Render rb = RunEngine(b, x, nullptr, t, block);
    const double db = 20.0 * std::log10(Rms(rb.l) / Rms(ra.l));
    CHECK(std::fabs(db - 6.0) < 1e-3, "q%d trim +6 dB gives %.4f dB", qi, db);
  }

  // 4. Changing calibration and trim while running: bounded and finite, every
  // medium, AUTO GAIN off and on, then back to unity. The meter reads |x * g|.
  for (int qi = 0; qi < fracture::kNumQualities; ++qi)
    for (bool auto_gain : {false, true}) {
      EngineSettings s = GuitarDefault();
      s.quality = static_cast<Quality>(qi);
      s.auto_gain = auto_gain;
      Engine e;
      e.Prepare(rate, s, true);
      const Render r = RunEngine(e, x, nullptr, s, block, [&](size_t pos, EngineSettings& c) {
        const double t = double(pos) / rate;
        c.input_gain = t < 0.3 ? 1.0f : (t < 0.6 ? gains[0] : gains[1]);
        c.output_gain = (t < 0.8 ? 1.0f / c.input_gain : 0.25f / c.input_gain);
      });
      float peak = 0.0f;
      CHECK(AllFinite(r, &peak), "q%d auto %d: non-finite output", qi, auto_gain);
      CHECK(peak < 4.0f, "q%d auto %d: peak %.2f during calibration changes", qi, auto_gain, peak);
      CHECK(e.fifo_errors() == 0, "q%d auto %d: fifo errors", qi, auto_gain);
    }
  {
    EngineSettings s = GuitarDefault();
    s.input_gain = 2.0f;
    Engine e;
    e.Prepare(rate, s, true);
    std::vector<float> o(256);
    e.Process(&x[0], nullptr, &o[0], &o[0] + 0, 0, s);  // n = 0: peak 0
    CHECK(e.input_peak() == 0.0f, "peak of an empty call %f", e.input_peak());
    std::vector<float> ol(256), orr(256);
    e.Process(&x[1000], nullptr, ol.data(), orr.data(), 256, s);
    float want = 0.0f;
    for (int i = 0; i < 256; ++i) want = std::max(want, std::fabs(2.0f * x[size_t(1000 + i)]));
    CHECK(e.input_peak() == want, "meter %f, want %f", e.input_peak(), want);
  }
}

// Calibration x AUTO GAIN matrix (report, docs/P3-INTEGRATION.md §3): what N
// does to the level and the sound, per medium, AUTO GAIN off and on.
//   A. A physically consistent interface: the host input is the same signal in
//      dBu, so its digital level falls as N rises (x * 10^((12-N)/20)). The
//      engine then sees the same input whatever N: output / input stays put.
//   B. A fixed digital input, N moved: AUTO GAIN off, the engine input changes
//      (and the tape media saturate differently); AUTO GAIN on, the wet level
//      is normalised and the 1/g output term makes the output follow -(N-12) dB.
//   C. Silence then the first transient, AUTO GAIN on, at both ends of N.
static void TestCalibrationMatrix() {
  std::printf("calibration x AUTO GAIN matrix (report; loudness in LUFS, ungated)\n");
  const double rate = 48000.0;
  const auto phrase = GuitarPhrase(rate, 6.0);
  const size_t from = size_t(1.0 * rate), to = phrase.size();
  auto block = [](size_t) { return 64; };
  const float ns[] = {-10.0f, 0.0f, 12.0f, 18.0f, 24.0f};
  auto render = [&](int qi, bool ag, float n, const std::vector<float>& x) {
    EngineSettings s = GuitarDefault();
    s.quality = static_cast<Quality>(qi);
    s.auto_gain = ag;
    s.input_gain = std::pow(10.0f, (n - 12.0f) / 20.0f);
    s.output_gain = 1.0f / s.input_gain;
    Engine e;
    e.Prepare(rate, s, true);
    return RunEngine(e, x, nullptr, s, block);
  };
  auto scaled = [&](float db) {
    std::vector<float> x(phrase.size());
    const float g = std::pow(10.0f, db / 20.0f);
    for (size_t i = 0; i < x.size(); ++i) x[i] = g * phrase[i];
    return x;
  };
  double worstA = 0.0;
  for (int qi = 0; qi < fracture::kNumQualities; ++qi)
    for (bool ag : {false, true}) {
      std::printf("  %-15s AG %-3s  A(out-in, dB):", kQualityNames[qi], ag ? "on" : "off");
      double d[std::size(ns)];
      for (size_t k = 0; k < std::size(ns); ++k) {
        const auto x = scaled(12.0f - ns[k]);
        Render in;
        in.l = x; in.r = x;
        d[k] = Loudness(render(qi, ag, ns[k], x), from, to) - Loudness(in, from, to);
        std::printf(" N%+.0f %+6.2f", ns[k], d[k]);
      }
      for (double v : d) worstA = std::max(worstA, std::abs(v - d[2]));  // ns[2] = +12, the house reference
      std::printf("\n  %-15s AG %-3s  B(out, LUFS): ", "", ag ? "on" : "off");
      for (float n : ns) std::printf(" N%+.0f %6.1f", n, Loudness(render(qi, ag, n, phrase), from, to));
      std::printf("\n");
    }
  // A: within float rounding of the gain pair, every medium and AUTO GAIN.
  CHECK(worstA < 0.05, "physically consistent input: output/input moved %.3f dB with N", worstA);
  std::printf("  A: largest change of output/input with N: %.4f dB\n", worstA);

  // C: AUTO GAIN after 1.5 s of silence, the first pluck at both ends of N.
  std::vector<Pluck> one = {{1.5, 110.0, 1.0}};
  const auto pluck = RenderPlucks(rate, 3.0, one);
  for (float n : {-10.0f, 24.0f}) {
    float worst = 0.0f;
    for (int qi = 0; qi < fracture::kNumQualities; ++qi) {
      float peak = 0.0f;
      const Render r = render(qi, true, n, pluck);
      CHECK(AllFinite(r, &peak) && peak < 4.0f, "first transient, N %+.0f q%d: peak %.2f", n, qi, peak);
      worst = std::max(worst, peak);
    }
    std::printf("  C: first transient after silence, AG on, N %+.0f: largest peak %.2f (input peak 0.50)\n", n, worst);
  }
}

int main(int argc, char** argv) {
  int arg = 1;
  if (argc > arg && std::string(argv[arg]) == "--foreign") {
    g_foreign = true;
    ++arg;
  }
  const std::string dir = argc > arg ? argv[arg] : "oracle";
  TestCoreMatchesOracle(dir);
  TestFillIndependence(dir);
  TestInstanceIsolation(dir);
  TestPotLaws();
  TestBlockSizeIndependence();
  TestLatencyAndBypass();
  TestTail();
  TestFreeze();
  TestFactoryPresets();
  TestPresetOnset();
  TestSeedAutomation();
  TestRateBridge();
  TestStability();
  TestBehaviour();
  TestQualificationMatrix();
  TestDeferredQualityChange();
  TestGainRamp();
  TestCalibrationAndTrim();
  TestCalibrationMatrix();
  std::printf(g_failures ? "%d FAILURES\n" : "all engine tests passed\n", g_failures);
  return g_failures ? 1 : 0;
}
