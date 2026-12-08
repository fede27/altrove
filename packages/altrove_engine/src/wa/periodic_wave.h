// Band-limited wavetables for the built-in oscillator types, ported from Chromium's
// PeriodicWaveHandler (3 ranges per octave, peak-normalised on the full-band table).
#pragma once

#include <vector>

namespace alt::wa {

enum class OscType { Sine, Square, Sawtooth, Triangle };

class PeriodicWave {
 public:
  static constexpr float kInterpolate2Point = 0.3f;
  static constexpr float kInterpolate3Point = 0.16f;

  PeriodicWave(float sampleRate, OscType type);

  unsigned size() const { return size_; }
  float rateScale() const { return rateScale_; }

  // Tables for the pitch range of `f` (Hz); factor 0..1 interpolates higher -> lower.
  void tablesFor(float f, const float*& lower, const float*& higher, float& factor) const;

 private:
  unsigned size_;
  unsigned ranges_;
  float lowestFundamental_;
  float rateScale_;
  std::vector<std::vector<float>> tables_;
};

}  // namespace alt::wa
