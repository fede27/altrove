// DynamicsCompressor, ported from Chromium's platform/audio/dynamics_compressor.cc
// (Copyright (C) 2011 Google Inc., BSD-3-Clause; see NOTICE). Includes the 6 ms look-ahead,
// the soft knee, the adaptive release and the automatic make-up gain, which together set
// the final loudness of the reference.
#pragma once

#include <vector>

namespace alt::wa {

class CompressorKernel {
 public:
  explicit CompressorKernel(float sampleRate);
  void reset();
  // src: 1 or 2 channels; dst: 2 channels. `frames` <= any size.
  void process(const float* const* src, int srcChannels, float* const* dst, int frames,
               float dbThreshold, float dbKnee, float ratio, float attack, float release);
  float reduction() const { return meteringGain_; }

 private:
  float kneeCurve(float x, float k) const;
  float saturate(float x, float k) const;
  float kAtSlope(float desiredSlope) const;
  float updateStaticCurveParameters(float dbThreshold, float dbKnee, float ratio);
  void setPreDelayTime(float seconds);

  static constexpr unsigned kMaxPreDelayFrames = 1024;
  static constexpr unsigned kMaxPreDelayFramesMask = kMaxPreDelayFrames - 1;
  static constexpr unsigned kDefaultPreDelayFrames = 256;

  float sampleRate_;
  std::vector<float> preDelay_[2];
  int preDelayReadIndex_ = 0;
  int preDelayWriteIndex_ = kDefaultPreDelayFrames;
  unsigned lastPreDelayFrames_ = kDefaultPreDelayFrames;
  float detectorAverage_ = 0;
  float compressorGain_ = 1;
  float meteringGain_ = 1;
  float meteringReleaseK_ = 0;
  float dbMaxAttackCompressionDiff_ = -1;

  float ratio_ = -1, slope_ = -1, linearThreshold_ = -1, dbThreshold_ = -1, dbKnee_ = -1;
  float kneeThreshold_ = -1, dbKneeThreshold_ = -1, dbYKneeThreshold_ = -1, knee_ = -1;
};

}  // namespace alt::wa
