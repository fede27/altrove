#include "periodic_wave.h"

#include <algorithm>
#include <cmath>
#include <complex>
#include <numbers>

#include "fft.h"

namespace alt::wa {

namespace {
constexpr unsigned kNumberOfOctaveBands = 3;
constexpr float kCentsPerOctave = 1200;
constexpr float kCentsPerRange = kCentsPerOctave / kNumberOfOctaveBands;

unsigned waveSize(float sr) { return sr <= 24000 ? 2048 : sr <= 88200 ? 4096 : 16384; }
}  // namespace

PeriodicWave::PeriodicWave(float sampleRate, OscType type)
    : size_(waveSize(sampleRate)),
      ranges_(static_cast<unsigned>(std::lround(kNumberOfOctaveBands * std::log2(static_cast<float>(waveSize(sampleRate)))))),
      lowestFundamental_(sampleRate / waveSize(sampleRate)),
      rateScale_(waveSize(sampleRate) / sampleRate) {
  const unsigned half = size_ / 2;
  // Fourier sine coefficients (GenerateBasicWaveform).
  std::vector<float> b(half, 0.0f);
  for (unsigned n = 1; n < half; ++n) {
    const float pi = 2 / (n * std::numbers::pi_v<float>);
    switch (type) {
      case OscType::Sine: b[n] = n == 1 ? 1.0f : 0.0f; break;
      case OscType::Square: b[n] = (n & 1) ? 2 * pi : 0.0f; break;
      case OscType::Sawtooth: b[n] = pi * ((n & 1) ? 1 : -1); break;
      case OscType::Triangle: b[n] = (n & 1) ? 2 * (pi * pi) * ((((n - 1) >> 1) & 1) ? -1 : 1) : 0.0f; break;
    }
  }

  // CreateBandLimitedTables: table = sum_{n=1..P} b[n] sin(2*pi*n*k/N), normalised by the
  // peak of the full-band table. The inverse FFT of bins (0, -i*b[n]*N/2) gives exactly that.
  RealFFT fft(static_cast<int>(size_));
  std::vector<std::complex<float>> bins(half + 1);
  float norm = 0.5f;
  tables_.resize(ranges_);
  for (unsigned r = 0; r < ranges_; ++r) {
    const float cull = std::pow(2.0f, -(r * kCentsPerRange) / kCentsPerOctave);
    const unsigned partials = static_cast<unsigned>(cull * half);
    std::fill(bins.begin(), bins.end(), std::complex<float>(0, 0));
    const unsigned keepEnd = std::min(half, partials + 1);
    for (unsigned n = 1; n < keepEnd; ++n) bins[n] = {0.0f, -b[n] * static_cast<float>(size_) / 2};
    auto& t = tables_[r];
    t.resize(size_);
    fft.inverse(bins.data(), t.data());
    if (r == 0) {
      float mx = 0;
      for (float v : t) mx = std::max(mx, std::fabs(v));
      if (mx > 0) norm = 1.0f / mx;
    }
    for (float& v : t) v *= norm;
  }
}

void PeriodicWave::tablesFor(float f, const float*& lower, const float*& higher, float& factor) const {
  f = std::fabs(f);
  const float ratio = f > 0 ? f / lowestFundamental_ : 0.5f;
  const float cents = std::log2(ratio) * kCentsPerOctave;
  const float range = std::clamp(1 + cents / kCentsPerRange, 0.0f, static_cast<float>(ranges_ - 1));
  const unsigned i1 = static_cast<unsigned>(range);
  const unsigned i2 = i1 < ranges_ - 1 ? i1 + 1 : i1;
  lower = tables_[i2].data();
  higher = tables_[i1].data();
  factor = range - i1;
}

}  // namespace alt::wa
