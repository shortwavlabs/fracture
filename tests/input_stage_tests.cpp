// FRACTURE — AUTO GAIN / input stage tests (docs/P1-PLAN.md, B2, B3, B5).
// Copyright 2026 Shortwav Labs. Outbound license pending owner confirmation
// (proposed AGPL-3.0-only); see docs/LICENSING.md.

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <vector>

#include "beads/gain_control.h"
#include "engine.h"
#include "input_stage.h"
#if FRACTURE_HAVE_PRISTINE_GAIN
#include "gain_control_pristine.h"
#endif

using fracture::InputStage;
using fracture::Quality;

static int g_failures = 0;
#define CHECK(cond, ...)                                              \
  do {                                                                \
    if (!(cond)) {                                                    \
      ++g_failures;                                                   \
      std::printf("  FAIL line %d: %s: ", __LINE__, #cond);           \
      std::printf(__VA_ARGS__);                                       \
      std::printf("\n");                                              \
    }                                                                 \
  } while (0)

static const double kTwoPi = 6.283185307179586;

// 24-bit codec values: exact in float and as int32 / 2^31. A codec has no
// negative zero, so neither does the stimulus.
static float Quantize(double x) {
  x = std::min(std::max(x, -1.0), 1.0 - 1.0 / 8388608.0);
  const float v = float(std::round(x * 8388608.0) / 8388608.0);
  return v == 0.0f ? 0.0f : v;
}

// Plucks, silence, loud, quiet, then plucks again; |restart_at| in seconds.
static void Stimulus(int rate, double seconds, std::vector<float>* l, std::vector<float>* r) {
  const size_t n = size_t(seconds * rate);
  l->resize(n);
  r->resize(n);
  uint32_t lcg = 1u;
  for (size_t i = 0; i < n; ++i) {
    const double t = double(i) / rate;
    double amp = 0.3;
    if (t >= 2 && t < 3) amp = 0.0;
    else if (t >= 3 && t < 5) amp = 0.95;
    else if (t >= 5 && t < 7) amp = 0.005;
    else if (t >= 7) amp = 0.5;
    const double env = std::exp(-std::fmod(t, 0.5) * 5.0);
    lcg = lcg * 1664525u + 1013904223u;
    const double noise = (double(lcg >> 8) / 16777216.0 - 0.5) * 2e-4;
    (*l)[i] = Quantize(amp * env * std::sin(kTwoPi * 196.0 * t) + noise);
    (*r)[i] = Quantize(amp * env * std::sin(kTwoPi * 247.0 * t) - noise);
  }
}

// --- B2: the overlay equals the unmodified upstream ---------------------------

static void TestMatchesPristine() {
#if FRACTURE_HAVE_PRISTINE_GAIN
  std::printf("overlay GainControl vs unmodified upstream (bit-exact)\n");
  const int rates[] = {48000, 32000, 24000};
  const uint8_t settings[] = {0, 1};  // automatic, manual unity
  for (int rate : rates) {
    const size_t quantum = size_t(rate / 4000);
    std::vector<float> l, r;
    Stimulus(rate, 10.0, &l, &r);
    for (int mode = 0; mode < 3; ++mode) {
      for (uint8_t setting : settings) {
        beads::GainControl overlay;
        pristine_gain::Pristine pristine;
        overlay.Init(float(rate), beads::GainControl::SoftClippingMode(mode), true);
        pristine.Init(float(rate), mode, true);
        pristine.SetManualGain(1.0f);  // the overlay's start state
        size_t first_diff = 0;
        bool same = true;
        std::vector<beads::FloatFrame> in(quantum), a(quantum);
        std::vector<float> bl(quantum), br(quantum);
        for (size_t pos = 0; pos + quantum <= l.size(); pos += quantum) {
          if (pos == size_t(7 * rate) / quantum * quantum) {
            overlay.Restart();
            pristine.Restart();
          }
          for (size_t i = 0; i < quantum; ++i) {
            in[i].l = l[pos + i];
            in[i].r = r[pos + i];
          }
          overlay.Process(true, setting, false, false, in.data(), a.data(), quantum);
          pristine.Process(setting, &l[pos], &r[pos], bl.data(), br.data(), quantum);
          for (size_t i = 0; i < quantum && same; ++i) {
            if (std::memcmp(&a[i].l, &bl[i], 4) || std::memcmp(&a[i].r, &br[i], 4)) {
              same = false;
              first_diff = pos + i;
            }
          }
        }
        CHECK(same, "rate %d mode %d setting %d differs at sample %zu", rate, mode, setting,
              first_diff);
        std::printf("  %5d Hz, soft clip mode %d, %-9s %s\n", rate, mode,
                    setting ? "manual" : "automatic", same ? "identical" : "DIFFERENT");
      }
    }
  }
#else
  std::printf("overlay GainControl vs unmodified upstream: NOT RUN (no pristine build on this compiler)\n");
#endif
}

// --- B3: behaviour against the firmware's time constants ----------------------

struct GainProbe {
  beads::GainControl gc;
  int rate;
  explicit GainProbe(int r) : rate(r) {
    gc.Init(float(r), beads::GainControl::SOFT_CLIPPING_MODE_OFF, true);
  }
  // Runs |seconds| of sine at |amp| (plus a noise floor); returns the gain
  // over the last 10 ms, measured as <out, in> / <in, in>.
  double Run(double seconds, double amp, double noise_floor = 0.0) {
    const size_t q = size_t(rate / 4000), n = size_t(seconds * rate) / q * q;
    const size_t tail = size_t(0.01 * rate);
    double num = 0.0, den = 0.0;
    beads::FloatFrame in[12], out[12];
    for (size_t pos = 0; pos < n; pos += q) {
      for (size_t i = 0; i < q; ++i) {
        const double t = double(t_++) / rate;
        lcg_ = lcg_ * 1664525u + 1013904223u;
        const double noise = (double(lcg_ >> 8) / 16777216.0 - 0.5) * 2.0 * noise_floor;
        in[i].l = in[i].r = float(amp * std::sin(kTwoPi * 220.0 * t) + noise);
      }
      gc.Process(true, 0, false, false, in, out, q);
      for (size_t i = 0; i < q; ++i) {
        CHECK(std::isfinite(out[i].l), "non-finite output");
        if (pos + i >= n - tail) {
          num += double(out[i].l) * in[i].l;
          den += double(in[i].l) * in[i].l;
        }
      }
    }
    return den > 0.0 ? num / den : 0.0;
  }
  uint64_t t_ = 0;
  uint32_t lcg_ = 7u;
};

static void TestBehaviour() {
  std::printf("AUTO GAIN behaviour (48 kHz Digital; gain = output / input)\n");
  {
    GainProbe p(48000);
    const double g05 = p.Run(0.5, 0.01), g3 = p.Run(2.5, 0.01), g7 = p.Run(4.0, 0.01);
    std::printf("  -40 dBFS sine: gain %.2f at 0.5 s (ignore phase), %.2f at 3 s, %.2f at 7 s\n",
                g05, g3, g7);
    CHECK(std::fabs(g05 - 1.8) < 0.01, "ignore phase gain %.3f, want 0.9 / 0.5", g05);
    CHECK(g7 <= 40.0 + 1e-3 && g7 > 39.0, "quiet input gain %.3f, want the 40x ceiling", g7);
  }
  {
    GainProbe p(48000);
    const double g = p.Run(7.0, 0.708);
    std::printf("  -3 dBFS sine: gain %.3f after learning (0.9 / peak = %.3f)\n", g, 0.9 / 0.708);
    CHECK(std::fabs(g - 0.9 / 0.708) < 0.03, "loud input gain %.3f", g);
  }
  {
    GainProbe p(48000);
    const double learned = p.Run(7.0, 0.1);
    const double after_silence = p.Run(30.0, 0.0, 1e-4);  // -80 dBFS floor
    std::printf("  -20 dBFS learned gain %.2f; after 30 s at a -80 dBFS floor: %.2f "
                "(noise amplification in pauses)\n", learned, after_silence);
    CHECK(after_silence <= 40.0 + 1e-3, "gain above the ceiling");
    // A transient: gain drops within ~0.2 s, then recovers at 2 s or 100 s.
    GainProbe q(48000);
    const double before = q.Run(7.0, 0.1);
    const double during = q.Run(0.05, 0.9);
    const double after_1s = q.Run(1.0, 0.1), after_5s = q.Run(4.0, 0.1);
    std::printf("  transient -1 dBFS for 50 ms on -20 dBFS: gain %.2f -> %.2f, "
                "%.2f after 1 s, %.2f after 5 s\n", before, during, after_1s, after_5s);
    CHECK(during < before, "no gain reduction on a transient");
  }
}

// More B3 cases, through GainControl alone: what a player meets.
static void TestPlayingCases() {
  std::printf("AUTO GAIN with playing-like input (48 kHz)\n");
  {
    // Dynamic picking: soft (-30 dBFS) and hard (-6 dBFS) plucks alternating every 250 ms.
    GainProbe p(48000);
    p.Run(7.0, 0.05);
    double lo = 1e9, hi = 0.0;
    for (int i = 0; i < 16; ++i) {
      const double g = p.Run(0.25, i % 2 ? 0.5 : 0.03);
      lo = std::min(lo, g);
      hi = std::max(hi, g);
    }
    std::printf("  dynamic picking (-30 / -6 dBFS every 250 ms): gain between %.2f and %.2f\n", lo, hi);
    CHECK(hi <= 40.0 + 1e-3, "gain above the ceiling");
  }
  {
    // A sustained chord decaying from -12 dBFS by 6 dB per second, for 4 s.
    GainProbe p(48000);
    p.Run(7.0, 0.25);
    const double g0 = p.Run(0.01, 0.25);
    double amp = 0.25, g = 0.0;
    for (int i = 0; i < 40; ++i, amp *= std::pow(10.0, -6.0 / 200.0)) g = p.Run(0.1, amp);
    std::printf("  sustained chord decaying 24 dB over 4 s: gain %.2f -> %.2f "
                "(slow release: the tail is not pulled up)\n", g0, g);
  }
  {
    // 30 s of near-silence after learning a -20 dBFS level, then a -6 dBFS pluck.
    GainProbe p(48000);
    p.Run(7.0, 0.1);
    const double before = p.Run(30.0, 0.0, 1e-4);
    beads::FloatFrame in[12], out[12];
    double peak = 0.0;
    for (size_t pos = 0; pos < size_t(0.1 * 48000); pos += 12) {
      for (size_t i = 0; i < 12; ++i) {
        const double t = double(pos + i) / 48000.0;
        in[i].l = in[i].r = float(0.5 * std::sin(kTwoPi * 220.0 * t));
      }
      p.gc.Process(true, 0, false, false, in, out, 12);
      for (size_t i = 0; i < 12; ++i) peak = std::max(peak, double(std::fabs(out[i].l)));
    }
    std::printf("  -6 dBFS pluck after 30 s of silence (gain %.2f): output peak %.2f "
                "(%+.1f dBFS) in its first 100 ms\n", before, peak, 20.0 * std::log10(peak));
    CHECK(std::isfinite(peak), "non-finite output");
  }
}

// --- B4: host rates. The gain stage runs at the native rate, so its gain
// trajectory must not depend on the host rate. Mix fully dry, no reverb or
// feedback: the output is the gain-controlled input, resampled. Gain and phase
// per 0.5 s window come from quadrature against the latency-delayed input sine.
// Dirty Tape's phase wanders: upstream applies its wow and flutter to the whole
// output, dry included (processor.cc), so only its magnitude is compared. The
// gain includes the processor's dry gain of 0.75.
static void TestHostRates() {
  std::printf("AUTO GAIN through the engine at 44.1 and 48 kHz (Mix dry; per 0.5 s window)\n");
  const char* names[] = {"Digital", "Vintage Digital", "Clean Tape", "Dirty Tape"};
  const double amp = 0.03, f = 220.0;
  for (int q = 0; q < fracture::kNumQualities; ++q) {
    std::vector<double> gains[2], phases[2];
    const double rates[] = {44100.0, 48000.0};
    for (int r = 0; r < 2; ++r) {
      fracture::EngineSettings s;
      s.quality = Quality(q);
      s.auto_gain = true;
      s.pots.mix = 0.0f;
      s.pots.reverb = 0.0f;
      s.pots.feedback = 0.0f;
      fracture::Engine e;
      e.Prepare(rates[r], s, true);
      const int block = 64, lat = e.latency(), win = int(rates[r] / 2);
      std::vector<float> in(block), l(block), rr(block);
      double c = 0.0, sn = 0.0;
      for (int n = 0, k = 0; n < int(9.0 * rates[r]); n += block) {
        for (int i = 0; i < block; ++i)
          in[size_t(i)] = float(amp * std::sin(kTwoPi * f * double(n + i) / rates[r]));
        e.Process(in.data(), nullptr, l.data(), rr.data(), block, s);
        for (int i = 0; i < block; ++i, ++k) {
          const double ph = kTwoPi * f * double(k - lat) / rates[r];
          c += l[size_t(i)] * std::sin(ph);
          sn += l[size_t(i)] * std::cos(ph);
          if ((k + 1) % win == 0) {
            gains[r].push_back(2.0 * std::hypot(c, sn) / win / amp);
            phases[r].push_back(std::atan2(sn, c) * 180.0 / 3.141592653589793);
            c = sn = 0.0;
          }
        }
      }
    }
    double worst = 0.0;
    for (size_t i = 1; i < std::min(gains[0].size(), gains[1].size()); ++i)  // skip the first window
      worst = std::max(worst, std::fabs(gains[0][i] / gains[1][i] - 1.0));
    std::printf("  %-15s gain at 0.5 s %.2f, 3 s %.2f, 8.5 s %.2f; phase %.0f, %.0f, %.0f deg; "
                "44.1 vs 48 kHz gain differs by at most %.2f%%\n",
                names[q], gains[1][0], gains[1][5], gains[1].back(), phases[1][0], phases[1][5],
                phases[1].back(), 100.0 * worst);
    CHECK(worst < 0.02, "%s: host rates differ by %.2f%%", names[q], 100.0 * worst);
  }
}

// --- B5: switching AUTO GAIN is smooth ----------------------------------------

static void TestToggle() {
  std::printf("AUTO GAIN toggling (crossfade %.0f ms, -20 dBFS sine, 48 kHz Digital)\n",
              InputStage::kToggleSeconds * 1000.0);
  InputStage s;
  s.Configure(Quality::kDigital, true);
  s.Snap(true);
  const int rate = 48000;
  const size_t q = 12;
  uint64_t t = 0;
  double prev = 0.0;
  // Runs |seconds|; returns the largest sample-to-sample step, and the gain of
  // each 1 ms (as <out, in> / <in, in>) when |gains| is given.
  auto run = [&](double seconds, bool on, std::vector<double>* gains) {
    beads::FloatFrame in[12], out[12];
    double max_step = 0.0, num = 0.0, den = 0.0;
    for (size_t pos = 0; pos < size_t(seconds * rate); pos += q) {
      for (size_t i = 0; i < q; ++i, ++t)
        in[i].l = in[i].r = float(0.1 * std::sin(kTwoPi * 220.0 * double(t) / rate));
      s.Process(on, in, out, q);
      for (size_t i = 0; i < q; ++i) {
        max_step = std::max(max_step, std::fabs(out[i].l - prev));
        prev = out[i].l;
        num += double(out[i].l) * in[i].l;
        den += double(in[i].l) * in[i].l;
        if (gains && (pos + i + 1) % 48 == 0) {
          gains->push_back(num / den);
          num = den = 0.0;
        }
      }
    }
    return max_step;
  };
  // |direction| +1: the gain must not fall; -1: must not rise.
  auto report = [](const char* what, const std::vector<double>& g, int direction, double step,
                   double steady) {
    bool monotonic = true;
    int moving = 0;
    for (size_t i = 1; i < g.size(); ++i) {
      if (direction * (g[i] - g[i - 1]) < -1e-4) monotonic = false;
      if (std::fabs(g[i] - g[i - 1]) > 1e-4) ++moving;
    }
    std::printf("  %s: gain %.2f -> %.2f (%+.1f dB) over %d ms, monotonic %s; max step %.4f "
                "(steady at the larger gain: %.4f)\n", what, g.front(), g.back(),
                20.0 * std::log10(g.back() / g.front()), moving, monotonic ? "yes" : "NO", step, steady);
    CHECK(monotonic, "%s: gain not monotonic while switching", what);
    CHECK(moving >= 45, "%s: switch lasted %d ms, want at least 50", what, moving);
    CHECK(step <= steady * 1.001, "%s: step %.5f exceeds steady %.5f", what, step, steady);
  };
  run(7.0, true, nullptr);  // learn
  const double steady_on = run(1.0, true, nullptr);
  std::vector<double> down, up;
  const double step_down = run(0.1, false, &down);
  run(3.0, false, nullptr);  // off: the automatic path keeps learning unheard
  const double step_up = run(0.1, true, &up);  // restarts learning, as the long press
  const double steady_after = run(1.0, true, nullptr);
  report("on -> off", down, -1, step_down, steady_on);
  report("off -> on", up, +1, step_up, std::max(steady_on, steady_after));
}

int main() {
  TestMatchesPristine();
  TestBehaviour();
  TestPlayingCases();
  TestHostRates();
  TestToggle();
  std::printf(g_failures ? "%d FAILURES\n" : "all input stage tests passed\n", g_failures);
  return g_failures ? 1 : 0;
}
