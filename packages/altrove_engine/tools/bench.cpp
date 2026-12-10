// Host benchmark with a load comparable to the reference graph (ARCHITECTURE §13):
// reverb (8.4 s stereo IR), ~50 static oscillators, 12 filtered stereo noise sources, tape
// delay + shaper + echo loop + compressor, and ~60 concurrent automated voices.
// Prints the real-time factor and the CPU share of one core.
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <vector>

#include "core/rng.h"
#include "wa/context.h"

using namespace alt;
using namespace alt::wa;
#ifdef ALTROVE_PROFILE
namespace alt::wa { extern double gProfile[16]; extern long long gProfileCount[16]; }
#endif

int main(int argc, char** argv) {
  const double sr = 48000, seconds = argc > 1 ? std::atof(argv[1]) : 60;
  const int mask = argc > 2 ? std::atoi(argv[2]) : 15;  // 1 reverb, 2 static oscillators, 4 noise, 8 voices
  Context c(sr);
  Rng r(1);

  auto noise = AudioBuffer::make(2, static_cast<int>(sr * 4), sr);
  for (int ch = 0; ch < 2; ++ch) for (auto& v : noise->data[ch]) v = static_cast<float>(r() * 2 - 1);
  auto ir = AudioBuffer::make(2, static_cast<int>(sr * 8.4), sr);
  for (int ch = 0; ch < 2; ++ch)
    for (int i = 0; i < ir->length; ++i) ir->data[ch][i] = static_cast<float>((r() * 2 - 1) * std::pow(1 - static_cast<double>(i) / ir->length, 2.4));

  auto& bus = c.gain(1);
  auto& revIn = c.gain(1);
  auto& conv = c.convolver();
  conv.swapKernel(ConvolverKernel::fromBuffer(*ir, true));
  auto& wet = c.gain(.5f);
  auto& tapeIn = c.gain(1);
  auto& tape = c.delay(.2);
  tape.delayTime.setValue(.03f);
  auto& shaper = c.waveShaper();
  auto curve = std::make_shared<std::vector<float>>(1024);
  for (int i = 0; i < 1024; ++i) { const double x = i / 1023.0 * 2 - 1; (*curve)[i] = static_cast<float>(std::tanh(1.2 * x) / 1.2); }
  shaper.setCurve(*curve);
  auto& tapeLp = c.biquad(BiquadType::Lowpass, 15000, .4f);
  auto& fog = c.biquad(BiquadType::Lowpass, 9000, .5f);
  auto& master = c.gain(.6f);
  auto& comp = c.compressor();
  comp.threshold.setValue(-20); comp.ratio.setValue(3); comp.attack.setValue(.05f); comp.release.setValue(.8f);
  auto& echo = c.delay(4);
  echo.delayTime.setValue(1.37f);
  auto& eLp = c.biquad(BiquadType::Lowpass, 2200);
  auto& fb = c.gain(.4f);
  bus.connect(tapeIn);
  if (mask & 1) bus.connect(revIn);
  bus.connect(echo);
  echo.connect(eLp).connect(fb).connect(echo);
  eLp.connect(tapeIn);
  revIn.connect(conv).connect(wet).connect(tapeIn);
  tapeIn.connect(tape).connect(shaper).connect(tapeLp).connect(fog).connect(master).connect(comp).connect(c.destination());
  auto& wow = c.osc(OscType::Sine, .37f);
  auto& wowG = c.gain(.0005f);
  wow.connect(wowG).connect(tape.delayTime);
  wow.start(0);

  // ~50 static oscillators: drone partials and slow LFOs into gains/filter frequencies.
  for (int i = 0; i < ((mask & 2) ? 24 : 0); ++i) {
    auto& o = c.osc(i % 3 ? OscType::Sine : OscType::Sawtooth, 55.0f * (1 + i % 7));
    auto& g = c.gain(.01f);
    o.connect(g).connect(bus);
    o.start(0);
    auto& l = c.osc(OscType::Sine, .01f + .03f * i);
    auto& lg = c.gain(.005f);
    l.connect(lg).connect(g.gain);
    l.start(0);
  }
  // 12 filtered stereo noise sources with LFO-swept bandpass filters.
  for (int i = 0; i < ((mask & 4) ? 12 : 0); ++i) {
    auto& s = c.bufferSource(noise.get());
    s.loop = true;
    s.playbackRate.setValue(.3f + .1f * i);
    auto& bp = c.biquad(BiquadType::Bandpass, 300 + 200 * i, 1.3f);
    auto& hp = c.biquad(BiquadType::Highpass, 900);
    auto& g = c.gain(.005f);
    s.connect(bp).connect(hp).connect(g).connect(fog);
    s.start(0, r() * 3);
    if (i % 2 == 0) {
      auto& l = c.osc(OscType::Sine, .06f);
      auto& lg = c.gain(100);
      l.connect(lg).connect(bp.frequency);
      l.start(0);
    }
  }

  std::vector<float> L(kQ), R(kQ);
  const int quanta = static_cast<int>(seconds * sr / kQ);
  const auto t0 = std::chrono::steady_clock::now();
  double peak = 0;
  int maxVoices = 0;
  for (int q = 0; q < quanta; ++q) {
    // A new automated voice every ~0.12 s, each ~7 s long: ~60 concurrent.
    if ((mask & 8) && q % 45 == 0) {
      Context::VoiceScope v(c);
      const double t = c.currentTime() + .05;
      const float fr = static_cast<float>(110 * std::pow(2, std::floor(r() * 24) / 12));
      auto& pan = c.panner(static_cast<float>(r() * 1.5 - .75));
      auto& lp = c.biquad(BiquadType::Lowpass, fr * 6);
      lp.frequency.setTargetAtTime(fr * 1.5f, t, 1.5);
      auto& e = c.gain(0);
      e.gain.setValueAtTime(0, t);
      e.gain.linearRampToValueAtTime(.04f, t + .06);
      e.gain.setTargetAtTime(0, t + .06, 1.5);
      for (int k = 0; k < 2; ++k) {
        auto& o = c.osc(OscType::Sawtooth, fr);
        o.detune.setValue(k ? 6.0f : -6.0f);
        o.connect(lp);
        o.start(t);
        o.stop(t + 7);
      }
      lp.connect(e).connect(pan).connect(bus);
    }
    c.render(L.data(), R.data());
    for (int i = 0; i < kQ; ++i) peak = std::max(peak, static_cast<double>(std::fabs(L[i])));
    maxVoices = std::max(maxVoices, c.stats().activeVoices);
  }
  const double secs = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
  std::printf("rendered %.0f s of audio in %.2f s: real-time factor %.1fx, CPU %.1f%% of one core\n", seconds, secs,
              seconds / secs, 100 * secs / seconds);
  std::printf("max concurrent voices %d, nodes %d, peak %.3f, stolen %lld\n", maxVoices, c.stats().activeNodes, peak,
              c.stats().stolenVoices);
#ifdef ALTROVE_PROFILE
  const char* names[] = {"gain", "biquad", "oscillator", "panner", "bufferSource", "waveShaper", "delay", "convolver", "compressor", "destination"};
  for (int k = 0; k < 10; ++k)
    if (gProfileCount[k])
      std::printf("  %-13s %6.2f s  %8.0f ns/quantum  (%lld)\n", names[k], gProfile[k], 1e9 * gProfile[k] / gProfileCount[k], gProfileCount[k]);
#endif
  return 0;
}
