#include "param.h"

#include <algorithm>
#include <cmath>

namespace alt::wa {

namespace {
// SetTarget converges: once within this relative distance it snaps to the target (as Chromium does),
// so long-settled params become constant and silent subgraphs can be detected.
constexpr double kTargetSnapRel = 1.5e-6;
constexpr double kTargetSnapAbs = 1e-9;
}  // namespace

void AudioParam::init(const double* clock, double sampleRate, float value, float minValue, float maxValue, Rate rate) {
  clock_ = clock;
  sr_ = sampleRate;
  min_ = minValue;
  max_ = maxValue;
  rate_ = rate;
  reset(value);
}

void AudioParam::reset(float value) {
  intrinsic_ = last_ = value;
  n_ = 0;
  anchored_ = false;
  anchorStart_ = 0;
  inputs_ = 0;
  dropped_ = 0;
  mod.clear();
}

void AudioParam::setValue(float v) {
  if (n_ == 0) {
    intrinsic_ = last_ = v;
    return;
  }
  setValueAtTime(v, clock_ ? *clock_ : 0);
}

void AudioParam::insert(const Event& e) {
  if (n_ == kMaxEvents) { ++dropped_; return; }
  int pos = n_;
  while (pos > next() && ev_[pos - 1].time > e.time) --pos;
  for (int i = n_; i > pos; --i) ev_[i] = ev_[i - 1];
  ev_[pos] = e;
  ++n_;
}

AudioParam& AudioParam::setValueAtTime(float v, double t) {
  insert({Type::Set, t, v, 0, clock_ ? *clock_ : 0});
  return *this;
}

// A ramp with no previous event starts from the current value at the time of the call: make
// that explicit with a Set event, so the start point stays fixed while the ramp is running.
void AudioParam::anchorRampStart() {
  if (n_ == 0 && !anchored_) {
    const double now = clock_ ? *clock_ : 0;
    insert({Type::Set, now, intrinsic_, 0, now});
  }
}

AudioParam& AudioParam::linearRampToValueAtTime(float v, double t) {
  anchorRampStart();
  insert({Type::Linear, t, v, 0, clock_ ? *clock_ : 0});
  return *this;
}

AudioParam& AudioParam::exponentialRampToValueAtTime(float v, double t) {
  anchorRampStart();
  insert({Type::Exponential, t, v, 0, clock_ ? *clock_ : 0});
  return *this;
}

AudioParam& AudioParam::setTargetAtTime(float target, double t, double timeConstant) {
  if (timeConstant <= 0) return setValueAtTime(target, t);
  insert({Type::Target, t, target, timeConstant, clock_ ? *clock_ : 0});
  return *this;
}

AudioParam& AudioParam::cancelScheduledValues(double t) {
  int keep = 0;
  while (keep < n_ && ev_[keep].time < t) ++keep;
  n_ = keep;
  if (n_ == 0) anchored_ = false;
  return *this;
}

void AudioParam::rampStart(double& t0, double& v0) const {
  const Event& r = ev_[next()];
  if (anchored_) {
    const Event& a = ev_[0];
    if (a.type == Type::Target) {
      // Spec: a ramp after a started SetTarget starts from the curve value when the ramp was scheduled.
      t0 = std::max(a.time, r.callTime);
      v0 = a.value + (anchorStart_ - a.value) * std::exp(-(t0 - a.time) / a.tau);
    } else {
      t0 = a.time;
      v0 = a.value;
    }
  } else {
    t0 = r.callTime;
    v0 = intrinsic_;
  }
}

double AudioParam::segmentValue(double t) const {
  if (nextIsRamp()) {
    const Event& e = ev_[next()];
    double t0, v0;
    rampStart(t0, v0);
    const double t1 = e.time, v1 = e.value;
    if (t1 <= t0) return v1;
    const double u = std::max(0.0, (t - t0) / (t1 - t0));
    if (e.type == Type::Linear) return v0 + (v1 - v0) * u;
    if (v0 == 0 || v0 * v1 < 0) return v0;
    return v0 * std::pow(v1 / v0, u);
  }
  if (anchored_) {
    const Event& a = ev_[0];
    if (a.type == Type::Target) return a.value + (anchorStart_ - a.value) * std::exp(-(t - a.time) / a.tau);
    return a.value;
  }
  return intrinsic_;
}

void AudioParam::startNext(double t) {
  const double before = segmentValue(t);
  if (anchored_) {
    for (int i = 1; i < n_; ++i) ev_[i - 1] = ev_[i];
    --n_;
  }
  anchored_ = true;
  anchorStart_ = before;
}

bool AudioParam::isConstantAt(int64_t frame0, float& v) const {
  if (inputs_ > 0) return false;
  const double tEnd = static_cast<double>(frame0 + kQ) / sr_;
  const double t0 = static_cast<double>(frame0) / sr_;
  if (n_ == 0) { v = intrinsic_; return true; }
  if (anchored_ && ev_[0].type == Type::Target) return false;
  if (anchored_) {
    if (n_ > 1 && ev_[1].time <= tEnd) return false;
    if (nextIsRamp()) return false;
    v = ev_[0].value;
    return true;
  }
  if (ev_[0].time <= tEnd || nextIsRamp() || ev_[0].time <= t0) return false;
  v = intrinsic_;
  return true;
}

const float* AudioParam::process(int64_t frame0, float* out, float& constant) {
  const double dt = 1.0 / sr_;
  const auto clampV = [this](double v) { return static_cast<float>(std::min<double>(max_, std::max<double>(min_, v))); };

  if (rate_ == Rate::K) {
    const double t = static_cast<double>(frame0) / sr_;
    while (next() < n_ && ev_[next()].time <= t) startNext(ev_[next()].time);
    double v = segmentValue(t);
    intrinsic_ = static_cast<float>(v);
    if (!mod.silent) v += mod.ch == 2 ? 0.5 * (mod.d[0][0] + mod.d[1][0]) : mod.d[0][0];
    mod.clear();
    constant = last_ = clampV(v);
    return nullptr;
  }

  bool allConst = true;
  double firstConst = 0;
  bool haveFirst = false;
  int k = 0;
  while (k < kQ) {
    const double t = static_cast<double>(frame0 + k) / sr_;
    while (next() < n_ && ev_[next()].time <= t) startNext(ev_[next()].time);

    int kEnd = kQ;
    if (next() < n_) {
      const double fe = std::ceil(ev_[next()].time * sr_) - static_cast<double>(frame0);
      if (fe < kEnd) kEnd = std::max(k + 1, static_cast<int>(fe));
    }

    if (nextIsRamp()) {
      const Event& e = ev_[next()];
      if (e.type == Type::Linear) {
        double t0, v0;
        rampStart(t0, v0);
        const double t1 = e.time, v1 = e.value, span = t1 - t0;
        for (int i = k; i < kEnd; ++i) {
          const double ti = static_cast<double>(frame0 + i) / sr_;
          out[i] = static_cast<float>(span <= 0 ? v1 : v0 + (v1 - v0) * std::max(0.0, (ti - t0) / span));
        }
      } else {
        double t0, v0;
        rampStart(t0, v0);
        const double t1 = e.time, v1 = e.value;
        if (v0 == 0 || v0 * v1 < 0 || t1 <= t0) {
          const float c = static_cast<float>(t1 <= t0 ? v1 : v0);
          for (int i = k; i < kEnd; ++i) out[i] = c;
        } else {
          double v = segmentValue(t);
          const double r = std::pow(v1 / v0, dt / (t1 - t0));
          for (int i = k; i < kEnd; ++i) { out[i] = static_cast<float>(v); v *= r; }
        }
      }
      allConst = false;
    } else if (anchored_ && ev_[0].type == Type::Target) {
      const Event& a = ev_[0];
      double v = segmentValue(t);
      const double c = std::exp(-dt / a.tau);
      for (int i = k; i < kEnd; ++i) { out[i] = static_cast<float>(v); v = a.value + (v - a.value) * c; }
      allConst = false;
    } else {
      const double c = segmentValue(t);
      for (int i = k; i < kEnd; ++i) out[i] = static_cast<float>(c);
      if (!haveFirst) { firstConst = c; haveFirst = true; }
      else if (c != firstConst) allConst = false;
    }
    k = kEnd;
  }

  intrinsic_ = out[kQ - 1];

  // Converged SetTarget becomes a plain value (Chromium does the same).
  if (anchored_ && n_ == 1 && ev_[0].type == Type::Target) {
    const double tg = ev_[0].value, d = std::fabs(intrinsic_ - tg);
    if (d <= kTargetSnapRel * std::fabs(tg) || d < kTargetSnapAbs) {
      ev_[0].type = Type::Set;
      intrinsic_ = static_cast<float>(tg);
    }
  }

  if (mod.silent) {
    if (allConst) {
      constant = last_ = clampV(out[0]);
      return nullptr;
    }
    for (int i = 0; i < kQ; ++i) out[i] = clampV(out[i]);
  } else {
    if (mod.ch == 2) for (int i = 0; i < kQ; ++i) out[i] = clampV(out[i] + 0.5f * (mod.d[0][i] + mod.d[1][i]));
    else for (int i = 0; i < kQ; ++i) out[i] = clampV(out[i] + mod.d[0][i]);
    mod.clear();
  }
  last_ = out[kQ - 1];
  return out;
}

}  // namespace alt::wa
