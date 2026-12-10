// Node behaviour: Web Audio spec formulas and Chromium details (see ARCHITECTURE §4.2).
#include <cmath>
#include <complex>
#include <memory>
#include <numbers>
#include <vector>

#include "core/rng.h"
#include "test.h"
#include "wa/context.h"
#include "wa/fft.h"

using namespace alt;
using namespace alt::wa;

namespace {
constexpr double kSr = 48000;

struct Out { std::vector<float> L, R; };

Out render(Context& c, int quanta) {
  Out o;
  float l[kQ], r[kQ];
  for (int q = 0; q < quanta; ++q) {
    c.render(l, r);
    o.L.insert(o.L.end(), l, l + kQ);
    o.R.insert(o.R.end(), r, r + kQ);
  }
  return o;
}

double peak(const std::vector<float>& x, size_t from = 0) {
  double m = 0;
  for (size_t i = from; i < x.size(); ++i) m = std::max(m, std::fabs(static_cast<double>(x[i])));
  return m;
}

// Magnitude response of a node chain at `hz`, from a steady sine.
double gainAt(BiquadType type, float f0, float q, float g, double hz) {
  Context c(kSr);
  auto& o = c.osc(OscType::Sine, static_cast<float>(hz));
  auto& b = c.biquad(type, f0, q);
  b.gain.setValue(g);
  o.connect(b).connect(c.destination());
  o.start(0);
  auto out = render(c, 400);
  return peak(out.L, out.L.size() / 2);
}

std::vector<double> spectrumDb(const std::vector<float>& x, size_t start, int n) {
  RealFFT fft(n);
  std::vector<float> w(n);
  for (int i = 0; i < n; ++i) w[i] = x[start + i] * static_cast<float>(0.5 - 0.5 * std::cos(2 * std::numbers::pi * i / n));
  std::vector<std::complex<float>> X(n / 2 + 1);
  fft.forward(w.data(), X.data());
  std::vector<double> db(n / 2 + 1);
  for (int k = 0; k <= n / 2; ++k) db[k] = 20 * std::log10(std::abs(X[k]) + 1e-12);
  return db;
}
}  // namespace

TEST(oscillator_sine_and_saw_are_normalised) {
  for (OscType t : {OscType::Sine, OscType::Sawtooth, OscType::Triangle}) {
    Context c(kSr);
    auto& o = c.osc(t, 220);
    o.connect(c.destination());
    o.start(0);
    auto out = render(c, 200);
    const double p = peak(out.L, 1000);
    CHECK(p > 0.9 && p < 1.1);
  }
}

TEST(oscillator_frequency_and_start_stop) {
  Context c(kSr);
  auto& o = c.osc(OscType::Sine, 1000);
  o.connect(c.destination());
  o.start(0.01);
  o.stop(0.03);
  auto out = render(c, 20);
  CHECK_EQ(out.L[400], 0.0f);
  CHECK_EQ(out.L[1500], 0.0f);
  int zc = 0;
  for (int i = 481; i < 1439; ++i) if ((out.L[i - 1] < 0) != (out.L[i] < 0)) ++zc;
  CHECK(zc >= 37 && zc <= 39);  // 1 kHz over 20 ms -> 40 crossings minus the edges
}

TEST(oscillator_saw_is_band_limited) {
  Context c(kSr);
  auto& o = c.osc(OscType::Sawtooth, 5000);
  o.connect(c.destination());
  o.start(0);
  auto out = render(c, 100);
  const int n = 8192;
  auto db = spectrumDb(out.L, 2048, n);
  // Harmonics of 5 kHz below Nyquist: 5, 10, 15, 20 kHz. Everything else must be quiet.
  double fund = -1e9, worst = -1e9;
  for (int k = 1; k <= n / 2; ++k) {
    const double hz = k * kSr / n;
    const double nearest = std::round(hz / 5000) * 5000;
    if (std::fabs(hz - 5000) < 30) fund = std::max(fund, db[k]);
    else if (std::fabs(hz - nearest) > 120 || nearest == 0) worst = std::max(worst, db[k]);
  }
  CHECK(fund - worst > 60);
}

TEST(biquad_lowpass_q_in_db) {
  // Web Audio lowpass: Q is in dB. Q=0 dB -> |H| = 1 at the cutoff; DC = 1; far above: small.
  CHECK_NEAR(gainAt(BiquadType::Lowpass, 1000, 0, 0, 1000), 1.0, 0.01);
  CHECK_NEAR(gainAt(BiquadType::Lowpass, 1000, 6, 0, 1000), std::pow(10, 6 / 20.0), 0.02);
  CHECK_NEAR(gainAt(BiquadType::Lowpass, 1000, 0, 0, 20), 1.0, 0.01);
  CHECK(gainAt(BiquadType::Lowpass, 1000, 0, 0, 10000) < 0.02);
}

TEST(biquad_highpass_bandpass_lowshelf) {
  CHECK(gainAt(BiquadType::Highpass, 900, 1, 0, 30) < 0.01);
  CHECK_NEAR(gainAt(BiquadType::Highpass, 900, 1, 0, 15000), 1.0, 0.02);
  CHECK_NEAR(gainAt(BiquadType::Bandpass, 700, 1.5f, 0, 700), 1.0, 0.01);
  CHECK(gainAt(BiquadType::Bandpass, 700, 8, 0, 3000) < 0.06);
  CHECK_NEAR(gainAt(BiquadType::Lowshelf, 220, 1, 3, 25), std::pow(10, 3 / 20.0), 0.02);
  CHECK_NEAR(gainAt(BiquadType::Lowshelf, 220, 1, 3, 12000), 1.0, 0.01);
}

TEST(biquad_automated_frequency_is_smooth_and_finite) {
  Context c(kSr);
  auto& o = c.osc(OscType::Sawtooth, 110);
  auto& lp = c.biquad(BiquadType::Lowpass, 660, 2);
  lp.frequency.setValueAtTime(88, 0).linearRampToValueAtTime(495, 1.8).setTargetAtTime(242, 1.8, 1.5);
  o.connect(lp).connect(c.destination());
  o.start(0);
  auto out = render(c, 1500);
  for (float v : out.L) CHECK(std::isfinite(v));
  CHECK(peak(out.L) < 2.5);
}

TEST(stereo_panner_equal_power) {
  for (float pan : {-1.0f, 0.0f, 0.6f, 1.0f}) {
    Context c(kSr);
    auto& o = c.osc(OscType::Sine, 300);
    auto& p = c.panner(pan);
    o.connect(p).connect(c.destination());
    o.start(0);
    auto out = render(c, 50);
    const double x = (pan + 1) / 2 * std::numbers::pi / 2;
    CHECK_NEAR(peak(out.L, 2000), std::cos(x), 0.01);
    CHECK_NEAR(peak(out.R, 2000), std::sin(x), 0.01);
  }
}

TEST(stereo_panner_stereo_input) {
  // Stereo input, pan -0.6: L = inL + inR*cos(x), R = inR*sin(x), x = (pan+1)*pi/2.
  Context c(kSr);
  auto buf = AudioBuffer::make(2, 4800, kSr);
  for (int i = 0; i < 4800; ++i) { buf->data[0][i] = 0.5f; buf->data[1][i] = 0.25f; }
  auto& s = c.bufferSource(buf.get());
  auto& p = c.panner(-0.6f);
  s.connect(p).connect(c.destination());
  s.start(0);
  auto out = render(c, 4);
  const double x = 0.4 * std::numbers::pi / 2;
  CHECK_NEAR(out.L[100], 0.5 + 0.25 * std::cos(x), 1e-5);
  CHECK_NEAR(out.R[100], 0.25 * std::sin(x), 1e-5);
}

TEST(waveshaper_curve_and_bitcrusher) {
  Context c(kSr);
  auto buf = AudioBuffer::make(1, 1000, kSr);
  for (int i = 0; i < 1000; ++i) buf->data[0][i] = -1.2f + 2.4f * i / 999;
  auto& s = c.bufferSource(buf.get());
  auto& ws = c.waveShaper();
  // The reference bitcrusher: 65536 points, quantised to 2^9 steps (L350).
  auto curve = std::make_shared<std::vector<float>>(65536);
  const double st = 512;
  for (int i = 0; i < 65536; ++i) (*curve)[i] = static_cast<float>(std::round((i / 65535.0 * 2 - 1) * st) / st);
  ws.setCurve(*curve);
  s.connect(ws).connect(c.destination());
  s.start(0);
  auto out = render(c, 8);
  CHECK_NEAR(out.L[0], -1, 1e-6);    // clamped below -1
  CHECK_NEAR(out.L[999], 1, 1e-6);   // clamped above 1
  // On the 1/512 grid, except the few inputs that fall between two curve points at a step.
  int onGrid = 0, total = 0;
  for (int i = 100; i < 900; ++i, ++total) {
    const double k = out.L[i] * st;
    if (std::fabs(k - std::round(k)) < 1e-3) ++onGrid;
  }
  CHECK(onGrid > total * 0.95);
}

TEST(delay_delays_and_interpolates) {
  Context c(kSr);
  auto buf = AudioBuffer::make(1, 1, kSr);
  buf->data[0][0] = 1;
  auto& s = c.bufferSource(buf.get());
  auto& d = c.delay(4);
  d.delayTime.setValue(0.01);  // 480 frames
  s.connect(d).connect(c.destination());
  s.start(0);
  auto out = render(c, 10);
  // delayTime is a float param (as in Chromium): 0.01f * 48000 = 479.99999.
  CHECK_NEAR(out.L[480], 1, 1e-4);
  CHECK_NEAR(out.L[479] + out.L[481], 0, 1e-4);
}

TEST(buffer_source_rate_loop_and_offset) {
  Context c(kSr);
  auto buf = AudioBuffer::make(1, 100, 24000);  // half the context rate: plays at half speed
  for (int i = 0; i < 100; ++i) buf->data[0][i] = static_cast<float>(i);
  auto& s = c.bufferSource(buf.get());
  s.loop = true;
  s.connect(c.destination());
  s.start(0, 10 / 24000.0);
  auto out = render(c, 2);
  CHECK_NEAR(out.L[0], 10, 1e-4);
  CHECK_NEAR(out.L[1], 10.5, 1e-4);
  // after wrapping (90 source frames = 180 output frames) we are back at the start
  CHECK_NEAR(out.L[180], 0, 1e-4);
}

TEST(convolver_normalisation_matches_chromium_formula) {
  auto ir = AudioBuffer::make(2, 48000, kSr);
  Rng r(3);
  for (int ch = 0; ch < 2; ++ch) for (auto& v : ir->data[ch]) v = static_cast<float>(r() * 2 - 1);
  double power = 0;
  for (int ch = 0; ch < 2; ++ch) for (float v : ir->data[ch]) power += v * v;
  power = std::sqrt(power / (2 * 48000.0));
  const double expected = 1 / power * std::pow(10, -58 * 0.05) * 44100 / kSr;
  CHECK_NEAR(ConvolverKernel::normalizationScale(*ir), expected, expected * 1e-3);
}

TEST(compressor_quiet_signal_gets_makeup_gain_only) {
  // Below threshold the Chromium compressor applies its make-up gain (no compression).
  Context c(kSr);
  auto& o = c.osc(OscType::Sine, 200);
  auto& g = c.gain(0.01f);
  auto& comp = c.compressor();
  comp.threshold.setValue(-20); comp.ratio.setValue(3); comp.attack.setValue(.05f); comp.release.setValue(.8f);
  o.connect(g).connect(comp).connect(c.destination());
  o.start(0);
  auto out = render(c, 400);
  const double gain = peak(out.L, 20000) / 0.01;
  CHECK(gain > 1.0 && gain < 4.0);
  // A loud signal is compressed relative to the quiet one.
  Context c2(kSr);
  auto& o2 = c2.osc(OscType::Sine, 200);
  auto& comp2 = c2.compressor();
  comp2.threshold.setValue(-20); comp2.ratio.setValue(3); comp2.attack.setValue(.05f); comp2.release.setValue(.8f);
  o2.connect(comp2).connect(c2.destination());
  o2.start(0);
  auto out2 = render(c2, 400);
  CHECK(peak(out2.L, 20000) < gain * 0.9);
}
