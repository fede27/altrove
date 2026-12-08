// Port of Chromium's DynamicsCompressor (BSD-3-Clause). Constants and arithmetic are kept as
// in the original, including float/double mixing, to match its output closely.
#include "compressor.h"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace alt::wa {

namespace {
constexpr float kMeteringReleaseTimeConstant = 0.325f;
constexpr float kPreDelay = 0.006f;
constexpr float kReleaseZone1 = 0.09f;
constexpr float kReleaseZone2 = 0.16f;
constexpr float kReleaseZone3 = 0.42f;
constexpr float kReleaseZone4 = 0.98f;
constexpr float kABase = 0.9999999999999998f * kReleaseZone1 + 1.8432219684323923e-16f * kReleaseZone2 -
                         1.9373394351676423e-16f * kReleaseZone3 + 8.824516011816245e-18f * kReleaseZone4;
constexpr float kBBase = -1.5788320352845888f * kReleaseZone1 + 2.3305837032074286f * kReleaseZone2 -
                         0.9141194204840429f * kReleaseZone3 + 0.1623677525612032f * kReleaseZone4;
constexpr float kCBase = 0.5334142869106424f * kReleaseZone1 - 1.272736789213631f * kReleaseZone2 +
                         0.9258856042207512f * kReleaseZone3 - 0.18656310191776226f * kReleaseZone4;
constexpr float kDBase = 0.08783463138207234f * kReleaseZone1 - 0.1694162967925622f * kReleaseZone2 +
                         0.08588057951595272f * kReleaseZone3 - 0.00429891410546283f * kReleaseZone4;
constexpr float kEBase = -0.042416883008123074f * kReleaseZone1 + 0.1115693827987602f * kReleaseZone2 -
                         0.09764676325265872f * kReleaseZone3 + 0.028494263462021576f * kReleaseZone4;
constexpr float kSatReleaseTime = 0.0025f;
constexpr float kPiOverTwoFloat = std::numbers::pi_v<float> / 2;

float ensureFinite(float x, float d) { return std::isfinite(x) ? x : d; }
float dbToLinear(float db) { return std::pow(10.0f, 0.05f * db); }
float linearToDb(float lin) { return 20 * std::log10(lin); }
float flushDenormal(float v) { return std::fabs(v) < 1.175494e-38f ? 0.0f : v; }
}  // namespace

CompressorKernel::CompressorKernel(float sampleRate) : sampleRate_(sampleRate) {
  for (auto& b : preDelay_) b.assign(kMaxPreDelayFrames, 0.0f);
  reset();
  meteringReleaseK_ = static_cast<float>(1 - std::exp(-1 / (sampleRate * static_cast<double>(kMeteringReleaseTimeConstant))));
}

void CompressorKernel::reset() {
  detectorAverage_ = 0;
  compressorGain_ = 1;
  meteringGain_ = 1;
  for (auto& b : preDelay_) std::fill(b.begin(), b.end(), 0.0f);
  preDelayReadIndex_ = 0;
  preDelayWriteIndex_ = kDefaultPreDelayFrames;
  dbMaxAttackCompressionDiff_ = -1;
}

void CompressorKernel::setPreDelayTime(float seconds) {
  unsigned frames = static_cast<unsigned>(seconds * sampleRate_);
  if (frames > kMaxPreDelayFrames - 1) frames = kMaxPreDelayFrames - 1;
  if (lastPreDelayFrames_ != frames) {
    lastPreDelayFrames_ = frames;
    for (auto& b : preDelay_) std::fill(b.begin(), b.end(), 0.0f);
    preDelayReadIndex_ = 0;
    preDelayWriteIndex_ = static_cast<int>(frames);
  }
}

float CompressorKernel::kneeCurve(float x, float k) const {
  if (x < linearThreshold_) return x;
  return linearThreshold_ + (1 - static_cast<float>(std::exp(static_cast<double>(-k * (x - linearThreshold_))))) / k;
}

float CompressorKernel::saturate(float x, float k) const {
  if (x < kneeThreshold_) return kneeCurve(x, k);
  const float dbX = linearToDb(x);
  const float dbY = dbYKneeThreshold_ + slope_ * (dbX - dbKneeThreshold_);
  return dbToLinear(dbY);
}

float CompressorKernel::kAtSlope(float desiredSlope) const {
  const float dbX = dbThreshold_ + dbKnee_;
  const float x = dbToLinear(dbX);
  float x2 = 1, dbX2 = 0;
  if (!(x < linearThreshold_)) {
    x2 = static_cast<float>(x * 1.001);
    dbX2 = linearToDb(x2);
  }
  float minK = 0.1f, maxK = 10000, k = 5, slope = 1;
  for (int i = 0; i < 15; ++i) {
    if (!(x < linearThreshold_)) {
      const float dbY = linearToDb(kneeCurve(x, k));
      const float dbY2 = linearToDb(kneeCurve(x2, k));
      slope = (dbY2 - dbY) / (dbX2 - dbX);
    }
    if (slope < desiredSlope) maxK = k; else minK = k;
    k = std::sqrt(minK * maxK);
  }
  return k;
}

float CompressorKernel::updateStaticCurveParameters(float dbThreshold, float dbKnee, float ratio) {
  if (dbThreshold != dbThreshold_ || dbKnee != dbKnee_ || ratio != ratio_) {
    dbThreshold_ = dbThreshold;
    linearThreshold_ = dbToLinear(dbThreshold);
    dbKnee_ = dbKnee;
    ratio_ = ratio;
    slope_ = 1 / ratio_;
    const float k = kAtSlope(1 / ratio_);
    dbKneeThreshold_ = dbThreshold + dbKnee;
    kneeThreshold_ = dbToLinear(dbKneeThreshold_);
    dbYKneeThreshold_ = linearToDb(kneeCurve(kneeThreshold_, k));
    knee_ = k;
  }
  return knee_;
}

void CompressorKernel::process(const float* const* src, int srcChannels, float* const* dst, int frames,
                               float dbThreshold, float dbKnee, float ratio, float attackTime, float releaseTime) {
  constexpr unsigned nCh = 2;
  const float sr = sampleRate_;
  const float k = updateStaticCurveParameters(dbThreshold, dbKnee, ratio);
  const float linearPostGain = std::pow(1 / saturate(1, k), 0.6f);
  const float attackFrames = std::max(0.001f, attackTime) * sr;
  const float releaseFrames = sr * releaseTime;
  const float satReleaseFrames = kSatReleaseTime * sr;
  const float a = releaseFrames * kABase, b = releaseFrames * kBBase, c = releaseFrames * kCBase,
              d = releaseFrames * kDBase, e = releaseFrames * kEBase;

  setPreDelayTime(kPreDelay);
  constexpr int kDivision = 32;

  int frameIndex = 0;
  while (frameIndex < frames) {
    detectorAverage_ = ensureFinite(detectorAverage_, 1);
    const float desiredGain = detectorAverage_;
    const float scaledDesiredGain = std::asin(desiredGain) / kPiOverTwoFloat;
    float envelopeRate = 0;
    const bool isReleasing = scaledDesiredGain > compressorGain_;
    float dbCompressionDiff;
    if (scaledDesiredGain == 0) dbCompressionDiff = isReleasing ? -1.0f : 1.0f;
    else dbCompressionDiff = linearToDb(compressorGain_ / scaledDesiredGain);

    if (isReleasing) {
      dbMaxAttackCompressionDiff_ = -1;
      dbCompressionDiff = ensureFinite(dbCompressionDiff, -1);
      float x = std::clamp(dbCompressionDiff, -12.0f, 0.0f);
      x = 0.25f * (x + 12);
      const float x2 = x * x, x3 = x2 * x, x4 = x2 * x2;
      const float calcReleaseFrames = a + b * x + c * x2 + d * x3 + e * x4;
      constexpr float kDbSpacing = 5;
      envelopeRate = dbToLinear(kDbSpacing / calcReleaseFrames);
    } else {
      dbCompressionDiff = ensureFinite(dbCompressionDiff, 1);
      if (dbMaxAttackCompressionDiff_ == -1 || dbMaxAttackCompressionDiff_ < dbCompressionDiff)
        dbMaxAttackCompressionDiff_ = dbCompressionDiff;
      const float effAttenDiff = std::max(0.5f, dbMaxAttackCompressionDiff_);
      const float x = 0.25f / effAttenDiff;
      envelopeRate = 1 - std::pow(x, 1 / attackFrames);
    }

    int preRead = preDelayReadIndex_, preWrite = preDelayWriteIndex_;
    float detectorAverage = detectorAverage_, compressorGain = compressorGain_;
    const int loopFrames = std::min(kDivision, frames - frameIndex);
    for (int f = 0; f < loopFrames; ++f) {
      float compressorInput = 0;
      for (unsigned j = 0; j < nCh; ++j) {
        const float s = src[static_cast<int>(j) < srcChannels ? j : 0][frameIndex];
        preDelay_[j][preWrite] = s;
        const float as = s > 0 ? s : -s;
        if (compressorInput < as) compressorInput = as;
      }
      const float absInput = compressorInput;
      const float shaped = saturate(absInput, k);
      const float attenuation = absInput <= 0.0001f ? 1 : shaped / absInput;
      const float dbAttenuation = std::max(2.0f, -linearToDb(attenuation));
      const float dbPerFrame = dbAttenuation / satReleaseFrames;
      const float satReleaseRate = dbToLinear(dbPerFrame) - 1;
      const bool isRelease = attenuation > detectorAverage;
      const float rate = isRelease ? satReleaseRate : 1;
      detectorAverage += (attenuation - detectorAverage) * rate;
      detectorAverage = std::min(1.0f, detectorAverage);
      detectorAverage = ensureFinite(detectorAverage, 1);

      if (envelopeRate < 1) {
        compressorGain += (scaledDesiredGain - compressorGain) * envelopeRate;
      } else {
        compressorGain *= envelopeRate;
        compressorGain = std::min(1.0f, compressorGain);
      }
      const float postWarp = static_cast<float>(std::sin(static_cast<double>(kPiOverTwoFloat * compressorGain)));
      const float totalGain = linearPostGain * postWarp;
      const float dbRealGain = linearToDb(postWarp);
      if (dbRealGain < meteringGain_) meteringGain_ = dbRealGain;
      else meteringGain_ += (dbRealGain - meteringGain_) * meteringReleaseK_;

      for (unsigned j = 0; j < nCh; ++j) dst[j][frameIndex] = preDelay_[j][preRead] * totalGain;
      ++frameIndex;
      preRead = (preRead + 1) & kMaxPreDelayFramesMask;
      preWrite = (preWrite + 1) & kMaxPreDelayFramesMask;
    }
    preDelayReadIndex_ = preRead;
    preDelayWriteIndex_ = preWrite;
    detectorAverage_ = flushDenormal(detectorAverage);
    compressorGain_ = flushDenormal(compressorGain);
  }
}

}  // namespace alt::wa
