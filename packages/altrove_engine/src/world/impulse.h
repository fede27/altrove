// impulse() (L289-L293): the generated reverb impulse response, with a seeded noise stream.
#pragma once

#include <cmath>
#include <memory>

#include "core/rng.h"
#include "wa/nodes.h"

namespace alt {

inline std::shared_ptr<wa::AudioBuffer> makeImpulse(double sampleRate, double seconds, Rng& rand) {
  const int len = static_cast<int>(std::floor(sampleRate * seconds));
  auto b = wa::AudioBuffer::make(2, len, sampleRate);
  for (int ch = 0; ch < 2; ++ch) {
    float* d = b->data[ch].data();
    double lp = 0, e = 0;
    const double att = sampleRate * .012;
    for (int i = 0; i < len; ++i) {
      const double t = static_cast<double>(i) / len;
      const double x = rand() * 2 - 1;
      lp += (x - lp) * (.45 - .33 * t);
      const double v = lp * std::pow(1 - t, 2.4) * (i < att ? i / att : 1);
      d[i] = static_cast<float>(v);  // Float32Array store
      e += v * v;                    // energy of the double value, as in the reference
    }
    const double s = 1 / std::sqrt(e != 0 ? e : 1);
    for (int i = 0; i < len; ++i) d[i] = static_cast<float>(d[i] * s);
  }
  return b;
}

// curve(k) (L288): the tape saturation.
inline void makeTapeCurve(double k, float* out1024) {
  const int n = 1024;
  for (int i = 0; i < n; ++i) {
    const double x = static_cast<double>(i) / (n - 1) * 2 - 1;
    out1024[i] = static_cast<float>(std::tanh(k * x) / k);
  }
}

}  // namespace alt
