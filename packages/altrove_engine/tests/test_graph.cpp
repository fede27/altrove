// Graph-level behaviour: voices, pools, feedback loops, numeric hygiene.
#include <cmath>
#include <memory>
#include <vector>

#include "core/rng.h"
#include "test.h"
#include "wa/context.h"

using namespace alt;
using namespace alt::wa;

namespace {
constexpr double kSr = 48000;
}

TEST(voices_are_released_after_their_sources_stop) {
  Context c(kSr);
  auto& bus = c.gain(1);
  bus.connect(c.destination());
  float l[kQ], r[kQ];
  for (int q = 0; q < 375 * 20; ++q) {  // 20 s
    if (q % 40 == 0) {
      Context::VoiceScope v(c);
      const double t = c.currentTime() + 0.05;
      auto& o = c.osc(OscType::Sawtooth, 220);
      auto& e = c.gain(0);
      auto& lp = c.biquad(BiquadType::Lowpass, 1200, 1);
      e.gain.setValueAtTime(0, t);
      e.gain.linearRampToValueAtTime(.1f, t + .01);
      e.gain.setTargetAtTime(0, t + .05, .3);
      o.connect(lp).connect(e).connect(bus);
      o.start(t);
      o.stop(t + 2);
    }
    c.render(l, r);
  }
  // A new voice every ~107 ms, each living ~2.15 s: about 21 active at any time.
  CHECK(c.stats().activeVoices >= 18 && c.stats().activeVoices <= 24);
  CHECK_EQ(c.stats().stolenVoices, 0LL);
  CHECK_EQ(c.stats().leakedVoices, 0LL);
  for (int q = 0; q < 375 * 3; ++q) c.render(l, r);
  CHECK_EQ(c.stats().activeVoices, 0);
}

TEST(pool_exhaustion_steals_oldest_voice) {
  PoolSizes small;
  small.voices = 8;
  small.oscillators = 8;
  Context c(kSr, small);
  auto& bus = c.gain(1);
  bus.connect(c.destination());
  for (int i = 0; i < 20; ++i) {
    Context::VoiceScope v(c);
    auto& o = c.osc(OscType::Sine, 440);
    o.connect(bus);
    o.start(0);
    o.stop(100);
  }
  CHECK(c.stats().stolenVoices >= 12);
  CHECK(c.stats().activeVoices <= 8);
  float l[kQ], r[kQ];
  c.render(l, r);
  for (float v : l) CHECK(std::isfinite(v));
}

TEST(echo_feedback_loop_is_stable_and_decays) {
  // The reference echo: delay 1.37 s -> lowpass 2200 -> feedback gain .55 -> delay (L301, L306).
  Context c(kSr);
  auto buf = AudioBuffer::make(1, 4800, kSr);
  Rng r(5);
  for (auto& v : buf->data[0]) v = static_cast<float>(r() * 2 - 1);
  auto& s = c.bufferSource(buf.get());
  auto& echo = c.delay(4);
  echo.delayTime.setValue(1.37f);
  auto& lp = c.biquad(BiquadType::Lowpass, 2200);
  auto& fb = c.gain(.55f);
  s.connect(echo);
  echo.connect(lp).connect(fb).connect(echo);
  lp.connect(c.destination());
  s.start(0);
  float l[kQ], rr[kQ];
  double firstEcho = 0, late = 0;
  for (int q = 0; q < 375 * 30; ++q) {
    c.render(l, rr);
    for (float v : l) {
      CHECK(std::isfinite(v));
      if (q < 375 * 2) firstEcho = std::max(firstEcho, static_cast<double>(std::fabs(v)));
      if (q > 375 * 28) late = std::max(late, static_cast<double>(std::fabs(v)));
    }
  }
  CHECK(firstEcho > 0.1);
  CHECK(late < firstEcho * 0.01);
}

TEST(modulated_params_lfo_into_gain_and_detune) {
  // Rhodes tremolo (L353): LFO -> depth gain -> trL.gain, and inverted into trR.gain.
  Context c(kSr);
  auto& src = c.osc(OscType::Sine, 300);
  auto& trL = c.gain(.85f);
  auto& trR = c.gain(.85f);
  auto& lfo = c.osc(OscType::Sine, 4.3f);
  auto& depth = c.gain(.25f);
  auto& inv = c.gain(-1);
  auto& pL = c.panner(-.6f);
  auto& pR = c.panner(.6f);
  src.connect(trL).connect(pL).connect(c.destination());
  src.connect(trR).connect(pR).connect(c.destination());
  lfo.connect(depth);
  depth.connect(trL.gain);
  depth.connect(inv).connect(trR.gain);
  src.start(0);
  lfo.start(0);
  float l[kQ], r[kQ];
  double maxL = 0, minL = 1e9;
  for (int q = 0; q < 375; ++q) {
    c.render(l, r);
    double m = 0;
    for (float v : l) m = std::max(m, static_cast<double>(std::fabs(v)));
    if (q > 10) { maxL = std::max(maxL, m); minL = std::min(minL, m); }
  }
  // Left = cos(.2*pi/2)*(.85+.25s) + cos(.8*pi/2)*(.85-.25s) = 1.071 + 0.161s -> ratio ~1.35.
  CHECK(maxL / minL > 1.3 && maxL / minL < 1.4);
}

TEST(static_graph_long_render_is_finite) {
  // A small replica of the master chain: noise -> filters -> tape delay with wow -> shaper -> comp.
  Context c(kSr);
  auto noise = AudioBuffer::make(2, 48000 * 4, kSr);
  Rng r(9);
  for (int ch = 0; ch < 2; ++ch) for (auto& v : noise->data[ch]) v = static_cast<float>(r() * 2 - 1);
  auto& s = c.bufferSource(noise.get());
  s.loop = true;
  s.playbackRate.setValue(.5f);
  auto& bp = c.biquad(BiquadType::Bandpass, 500, 1.3f);
  auto& lfo = c.osc(OscType::Sine, .06f);
  auto& lg = c.gain(320);
  lfo.connect(lg).connect(bp.frequency);
  auto& tape = c.delay(.2);
  tape.delayTime.setValue(.03f);
  auto& wow = c.osc(OscType::Sine, .37f);
  auto& wowG = c.gain(.002f);
  wow.connect(wowG).connect(tape.delayTime);
  auto& sh = c.waveShaper();
  auto curve = std::make_shared<std::vector<float>>(1024);
  for (int i = 0; i < 1024; ++i) { const double x = i / 1023.0 * 2 - 1; (*curve)[i] = static_cast<float>(std::tanh(2 * x) / 2); }
  sh.setCurve(*curve);
  auto& comp = c.compressor();
  comp.threshold.setValue(-20); comp.ratio.setValue(3); comp.attack.setValue(.05f); comp.release.setValue(.8f);
  s.connect(bp).connect(tape).connect(sh).connect(comp).connect(c.destination());
  s.start(0, 1.3);
  lfo.start(0);
  wow.start(0);
  float l[kQ], rr[kQ];
  double pk = 0;
  for (int q = 0; q < 375 * 60; ++q) {
    c.render(l, rr);
    for (int i = 0; i < kQ; ++i) {
      CHECK(std::isfinite(l[i]) && std::isfinite(rr[i]));
      pk = std::max(pk, static_cast<double>(std::fabs(l[i])));
    }
  }
  CHECK(pk > 0.01 && pk < 1.0);
}
