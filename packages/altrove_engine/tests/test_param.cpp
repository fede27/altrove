// AudioParam automation against the formulas of the Web Audio spec (§1.6.3).
#include <cmath>
#include <vector>

#include "test.h"
#include "wa/param.h"

using namespace alt::wa;

namespace {
constexpr double kSr = 48000;

struct Harness {
  double now = 0;
  AudioParam p;
  int64_t frame = 0;
  explicit Harness(float v, AudioParam::Rate rate = AudioParam::Rate::A) { p.init(&now, kSr, v, -1e30f, 1e30f, rate); }
  // Renders `quanta` quanta and returns one value per sample frame.
  std::vector<float> run(int quanta) {
    std::vector<float> out;
    float scratch[kQ];
    for (int q = 0; q < quanta; ++q) {
      float c;
      const float* v = p.process(frame, scratch, c);
      for (int i = 0; i < kQ; ++i) out.push_back(v ? v[i] : c);
      frame += kQ;
      now = frame / kSr;
    }
    return out;
  }
};

double t(int frame) { return frame / kSr; }
}  // namespace

TEST(param_set_and_linear_ramp) {
  Harness h(5);
  h.p.setValueAtTime(0, 0.01).linearRampToValueAtTime(1, 0.05);
  auto v = h.run(30);
  for (int f = 0; f < static_cast<int>(v.size()); ++f) {
    double e = t(f) < 0.01 ? 5 : t(f) >= 0.05 ? 1 : (t(f) - 0.01) / 0.04;
    CHECK_NEAR(v[f], e, 1e-5);
  }
}

TEST(param_exponential_ramp) {
  Harness h(0);
  h.p.setValueAtTime(880, 0).exponentialRampToValueAtTime(110, 0.5);
  auto v = h.run(200);
  for (int f = 0; f < static_cast<int>(v.size()); f += 97) {
    double e = t(f) >= 0.5 ? 110 : 880 * std::pow(110.0 / 880.0, t(f) / 0.5);
    CHECK_NEAR(v[f], e, e * 2e-5);
  }
}

TEST(param_exponential_ramp_from_zero_holds) {
  Harness h(0);
  h.p.setValueAtTime(0, 0).exponentialRampToValueAtTime(1, 0.01);
  auto v = h.run(5);
  CHECK_NEAR(v[100], 0, 0);
  CHECK_NEAR(v[600], 1, 0);
}

TEST(param_set_target) {
  Harness h(1);
  h.p.setTargetAtTime(0.25, 0.02, 0.3);
  auto v = h.run(400);
  for (int f = 0; f < static_cast<int>(v.size()); f += 131) {
    double e = t(f) < 0.02 ? 1 : 0.25 + 0.75 * std::exp(-(t(f) - 0.02) / 0.3);
    CHECK_NEAR(v[f], e, 2e-5);
  }
}

TEST(param_envelope_pattern_from_reference) {
  // playTerm: setValueAtTime(0,t); linearRamp(lvl, t+.06); setTargetAtTime(0, t+.06, 2.2)
  Harness h(0);
  const double t0 = 0.1, lvl = 0.16;
  h.p.setValueAtTime(0, t0).linearRampToValueAtTime(lvl, t0 + .06).setTargetAtTime(0, t0 + .06, 2.2);
  auto v = h.run(800);
  for (int f = 0; f < static_cast<int>(v.size()); f += 53) {
    const double tt = t(f);
    double e = tt < t0 ? 0 : tt < t0 + .06 ? lvl * (tt - t0) / .06 : lvl * std::exp(-(tt - t0 - .06) / 2.2);
    CHECK_NEAR(v[f], e, 1e-5);
  }
}

TEST(param_set_target_chain_uses_value_at_start) {
  // apply() issues setTargetAtTime at "now" repeatedly; each starts from the current curve value.
  Harness h(0);
  h.p.setTargetAtTime(1, 0, 0.1);
  h.run(75);  // 0.2 s
  const double at = h.now;
  const double v0 = 1 - std::exp(-at / 0.1);
  h.p.setTargetAtTime(0.5, at, 0.4);
  auto v = h.run(75);
  for (int i = 0; i < static_cast<int>(v.size()); i += 61) {
    double e = 0.5 + (v0 - 0.5) * std::exp(-(i / kSr) / 0.4);
    CHECK_NEAR(v[i], e, 3e-5);
  }
}

TEST(param_cancel_follows_spec) {
  // Spec: cancelling an active ramp restores the value from before it (a discontinuity)...
  Harness h(0);
  h.p.setValueAtTime(0, 0).linearRampToValueAtTime(1, 1);
  h.run(100);
  CHECK(h.p.value() > 0.2f);
  h.p.cancelScheduledValues(h.now);
  auto v = h.run(1);
  CHECK_NEAR(v[0], 0, 0);
  // ...while cancelling after a started SetTarget (what regen() does on the wet gain, L362)
  // keeps the curve, so the new SetTarget continues from the current value.
  Harness w(0.5);
  w.p.setTargetAtTime(0.8f, 0, 0.6);
  w.run(100);
  const float before = w.p.value();
  w.p.cancelScheduledValues(w.now);
  w.p.setTargetAtTime(0, w.now, 0.08);
  auto x = w.run(1);
  CHECK_NEAR(x[0], before, 2e-3);
  CHECK(x[127] < x[0]);
}

TEST(param_ramp_without_previous_event) {
  Harness h(2);
  h.run(10);
  const double callTime = h.now;
  h.p.linearRampToValueAtTime(4, callTime + 0.1);
  auto v = h.run(40);
  for (int i = 0; i < static_cast<int>(v.size()); i += 50) {
    const double tt = callTime + i / kSr;
    double e = tt >= callTime + 0.1 ? 4 : 2 + 2 * (tt - callTime) / 0.1;
    CHECK_NEAR(v[i], e, 1e-4);
  }
}

TEST(param_k_rate_uses_quantum_start) {
  Harness h(0, AudioParam::Rate::K);
  h.p.setValueAtTime(0, 0).linearRampToValueAtTime(1, 1);
  auto v = h.run(3);
  CHECK_NEAR(v[0], 0, 1e-7);
  CHECK_NEAR(v[127], 0, 1e-7);
  CHECK_NEAR(v[128], kQ / kSr, 1e-6);
}

TEST(param_breath_pattern_runs_for_hours_without_overflow) {
  // loStep: every two bars setValueAtTime + two linear ramps on lMus.gain (L754-L756).
  Harness h(1);
  const double T2 = 10.0;  // two bars at 48 BPM
  double next = 0.05;
  for (int q = 0; q < static_cast<int>(3 * 3600 * kSr / kQ); ++q) {
    if (h.now + 0.3 > next) {
      h.p.setValueAtTime(0.5, next).linearRampToValueAtTime(1, next + T2 * .45).linearRampToValueAtTime(0.5, next + T2);
      next += T2;
    }
    h.run(1);
  }
  CHECK(h.p.eventCount() <= 6);  // anchor + current ramp + the next batch of three
  CHECK_EQ(h.p.droppedEvents(), 0);
  CHECK(h.p.value() >= 0.5f && h.p.value() <= 1.0f);
}

TEST(param_modulation_input_adds_and_clamps) {
  double now = 0;
  AudioParam p;
  p.init(&now, kSr, 100, 0, 1000);
  p.mod.zero(1);
  for (int i = 0; i < kQ; ++i) p.mod.d[0][i] = i < 64 ? 50.0f : -500.0f;
  float s[kQ], c;
  const float* v = p.process(0, s, c);
  CHECK(v != nullptr);
  CHECK_NEAR(v[0], 150, 0);
  CHECK_NEAR(v[100], 0, 0);
}
