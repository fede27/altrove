#include <complex>
#include <numbers>
#include <vector>

#include "core/rng.h"
#include "test.h"
#include "wa/convolver_engine.h"
#include "wa/fft.h"

using namespace alt;
using namespace alt::wa;

TEST(fft_matches_naive_dft) {
  for (int n : {4, 16, 256}) {
    RealFFT fft(n);
    Rng r(7);
    std::vector<float> x(n);
    for (auto& v : x) v = static_cast<float>(r() * 2 - 1);
    std::vector<std::complex<float>> X(n / 2 + 1);
    fft.forward(x.data(), X.data());
    for (int k = 0; k <= n / 2; ++k) {
      std::complex<double> s = 0;
      for (int t = 0; t < n; ++t) s += static_cast<double>(x[t]) * std::polar(1.0, -2 * std::numbers::pi * k * t / n);
      CHECK_NEAR(X[k].real(), s.real(), 1e-4 * n);
      CHECK_NEAR(X[k].imag(), s.imag(), 1e-4 * n);
    }
    std::vector<float> y(n);
    fft.inverse(X.data(), y.data());
    for (int t = 0; t < n; ++t) CHECK_NEAR(y[t], x[t], 1e-5);
  }
}

TEST(partitioned_convolver_equals_direct) {
  // IR long enough to exercise all three stages (head 128, 2048, 16384).
  const size_t irLen = 50000, inLen = 128 * 600;
  Rng r(11);
  std::vector<float> ir(irLen), in(inLen);
  for (size_t i = 0; i < irLen; ++i) ir[i] = static_cast<float>((r() * 2 - 1) * std::exp(-3.0 * i / irLen));
  for (auto& v : in) v = static_cast<float>(r() * 2 - 1) * (r() < 0.1 ? 1.0f : 0.0f);
  const float scale = 0.5f;
  PartitionedConvolver conv(ir.data(), irLen, scale);
  std::vector<float> out(inLen);
  for (size_t b = 0; b < inLen; b += 128) conv.process(&in[b], &out[b]);
  double maxErr = 0, maxRef = 0;
  for (size_t n = 0; n < inLen; n += 37) {
    double s = 0;
    for (size_t j = 0; j <= n && j < irLen; ++j) s += static_cast<double>(ir[j]) * in[n - j];
    s *= scale;
    maxErr = std::max(maxErr, std::fabs(s - out[n]));
    maxRef = std::max(maxRef, std::fabs(s));
  }
  CHECK(maxRef > 0.1);
  CHECK(maxErr < 2e-4 * maxRef * 10);
}
