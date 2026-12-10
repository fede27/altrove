#include "param.h"

#include <algorithm>
#include <cmath>

namespace alt::wa {

namespace {
// Chromium's HasSetTargetConverged(): a SetTarget is considered done after 10 time constants, or
// once the value is within exp(-10) of the target (relative to the value; absolute for target 0).
// From then on the value is exactly the target.
constexpr float kTimeConstantsToConverge = 10.0f;
constexpr float kSetTargetThreshold = 4.539992976248485e-05f;

bool hasSetTargetConverged(float value, float target, double now, double start, double tau) {
  if (now > start + kTimeConstantsToConverge * tau) return true;
  if (target == 0 && std::fabs(value) < kSetTargetThreshold) return true;
  if (target != 0 && std::fabs(target - value) < kSetTargetThreshold * std::fabs(value)) return true;
  return false;
}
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
  double before = segmentValue(t);
  // A SetTarget starts from the value of the previous frame when the previous automation was a
  // (still moving) SetTarget, as Chromium does; constant segments and finished ramps give their value.
  const bool prevMoving = anchored_ && ev_[0].type == Type::Target && !nextIsRamp();
  if (prevMoving) before = lastOut_;
  if (anchored_) {
    for (int i = 1; i < n_; ++i) ev_[i - 1] = ev_[i];
    --n_;
  }
  anchored_ = true;
  anchorStart_ = before;
  targetFresh_ = ev_[0].type == Type::Target;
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
    if (anchored_ && ev_[0].type == Type::Target && next() >= n_ &&
        hasSetTargetConverged(static_cast<float>(v), ev_[0].value, t, ev_[0].time, ev_[0].tau)) {
      ev_[0].type = Type::Set;
      v = ev_[0].value;
    }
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
  lastOut_ = intrinsic_;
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
      // Chromium's ProcessSetTarget: exact value at the event's first frame, then from the last
      // output one discrete step per frame; four frames at a time in float (the x86 kernel), the
      // rest in double. In float the approach can stall just short of the target until it is
      // declared converged (10 time constants), and that is part of the sound we match.
      Event& a = ev_[0];
      const float target = a.value;
      const double dtc = 1 - std::exp(-1 / (a.tau * sr_));
      float value;
      if (targetFresh_) {
        targetFresh_ = false;
        value = static_cast<float>(anchorStart_);
        const double el = t - a.time;
        if (el > 0) value = static_cast<float>(target + (static_cast<double>(value) - target) * std::exp(-el / a.tau));
      } else {
        value = lastOut_;
        value = static_cast<float>(value + (target - value) * dtc);
      }
      if (hasSetTargetConverged(value, target, t, a.time, a.tau)) {
        a.type = Type::Set;
        for (int i = k; i < kEnd; ++i) out[i] = target;
        if (!haveFirst) { firstConst = target; haveFirst = true; }
        else if (target != firstConst) allConst = false;
      } else {
        const float c0 = static_cast<float>(dtc);
        const float c1 = c0 * (2 - c0);
        const float c2 = c0 * ((c0 - 3) * c0 + 3);
        const float c3 = c0 * (c0 * ((4 - c0) * c0 - 6) + 4);
        int i = k;
        const int trunc = k + ((kEnd - k) / 4) * 4;
        for (; i < trunc; i += 4) {
          const float delta = target - value;
          out[i] = value;
          out[i + 1] = value + delta * c0;
          out[i + 2] = value + delta * c1;
          out[i + 3] = value + delta * c2;
          value += delta * c3;
        }
        double acc = value;
        for (; i < kEnd; ++i) {
          out[i] = static_cast<float>(acc);
          acc += (target - acc) * dtc;
        }
        allConst = false;
      }
    } else {
      const double c = segmentValue(t);
      for (int i = k; i < kEnd; ++i) out[i] = static_cast<float>(c);
      if (!haveFirst) { firstConst = c; haveFirst = true; }
      else if (c != firstConst) allConst = false;
    }
    lastOut_ = out[kEnd - 1];
    k = kEnd;
  }

  intrinsic_ = out[kQ - 1];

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
