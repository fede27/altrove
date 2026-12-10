// The lo-fi invariants of the brief (ARCHITECTURE §5.4, §12.2), checked on the native composer:
// 500 bars at each station's depth and the Marea, two seeds; and the descent.
#include <cmath>
#include <cstdio>
#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "engine/engine.h"
#include "test.h"

using namespace alt;

namespace {

const LofiBank* bank() {
  static std::unique_ptr<LofiBank> b = [] { Rng r(0xBA4C0001u); return LofiBank::build(r); }();
  return b.get();
}

struct Calls final : TraceSink {
  std::vector<std::vector<double>> sections, kicks, hats, snares, bass;
  void call(int64_t, const char* fn, const double* a, int n) override {
    const std::string f = fn;
    std::vector<double> v(a, a + n);
    if (f == "nextSection") sections.push_back(v);
    else if (f == "loKick") kicks.push_back(v);
    else if (f == "loHat") hats.push_back(v);
    else if (f == "loSnare") snares.push_back(v);
    else if (f == "loBass") bass.push_back(v);
  }
};

AltCommand cmd(int type, int a = 0, int b = 0, double value = 0) {
  AltCommand c{};
  c.type = type; c.a = a; c.b = b; c.value = value;
  return c;
}

std::unique_ptr<Engine> lofiEngine(uint32_t seed, const std::string& json, TraceSink* trace) {
  EngineOptions o;
  o.diceSeed = seed;
  o.worker = false;
  o.controlOnly = true;
  auto e = std::make_unique<Engine>(48000, o);
  e->world().setBank(bank());
  if (trace) e->world().setTrace(trace);
  uint32_t hashes[ref::kEnvCount] = {11, 22, 33, 44, 55, 66, seed * 2654435761u};
  e->loadState(json, hashes);
  e->post(cmd(ALT_CMD_PLAY, 1));
  return e;
}

void renderTicks(Engine& e, int64_t ticks, const std::function<void()>& each = {}) {
  float buf[2 * wa::kQ];
  while (e.world().tickIndex() < ticks) {
    const int64_t k = e.world().tickIndex();
    e.render(buf, wa::kQ);
    if (each && e.world().tickIndex() != k) each();
  }
}

}  // namespace

TEST(lofi_form_and_density_by_depth) {
  for (uint32_t seed : {61u, 62u}) {
    for (double d : {.02, .26, .5, .74, .98}) {
      Calls calls;
      char json[160];
      std::snprintf(json, sizeof json, R"({"env":"lofi","desc":0,"e":{"lofi":{"axis":%.2f}}})", d);
      auto e = lofiEngine(seed * 100 + static_cast<uint32_t>(d * 100), json, &calls);
      const double sd = 60 / (76 - 28 * d) / 4, bar = 16 * sd;
      const int64_t ticks = static_cast<int64_t>(std::ceil(500 * bar * 10)) + 20;
      bool deepIntroOrBreak = false, deepFill = false;
      int lastSec = -1;
      renderTicks(*e, ticks, [&] {
        const auto p = e->world().lofiProbe();
        if (p.sec != lastSec) {
          if (d >= .35 && (p.sec == ref::kSecIntro || p.sec == ref::kSecBrk)) deepIntroOrBreak = true;
          lastSec = p.sec;
        }
        if (d >= .35 && p.fill != 0) deepFill = true;
      });
      // one clock: every section starts on a bar line of the same grid; BPM = 76 - 28 d
      bool grid = !calls.sections.empty(), tempo = true;
      const double t0 = calls.sections.empty() ? 0 : calls.sections[0][0];
      for (const auto& s : calls.sections) {
        const double bars = (s[0] - t0) / bar;
        if (std::fabs(bars - std::round(bars)) > 1e-6) grid = false;
        if (std::fabs(s[2] - sd) > 1e-15) tempo = false;
      }
      const int bars = static_cast<int>(std::round((calls.sections.back()[0] - t0) / bar));
      std::printf("    seed %u depth %.2f: %d bars, %zu sections, per bar kick %.2f hat %.2f snare %.2f bass %.2f\n", seed, d, bars,
                  calls.sections.size(), calls.kicks.size() / 500.0, calls.hats.size() / 500.0, calls.snares.size() / 500.0, calls.bass.size() / 500.0);
      CHECK(bars >= 480);
      CHECK(grid);
      CHECK(tempo);
      CHECK(!deepIntroOrBreak);  // beyond the Lamp: no intro and no pause start
      CHECK(!deepFill);          // beyond the Lamp: no fills or stops
      // hats leave first, the snare turns into a brush and leaves, the kick shrinks to the one,
      // the bass becomes the breathing sub
      if (d >= .26) CHECK(calls.hats.empty());
      if (d >= .74) { CHECK(calls.kicks.empty()); CHECK(calls.snares.empty()); }
      if (d >= .98) CHECK(calls.bass.empty());
      if (d >= .35 && d < .74) CHECK(calls.kicks.size() <= 502);  // only the one, once a bar
    }
  }
}

TEST(lofi_descent_reaches_the_tide_and_stays) {
  // 45 minutes for the whole path: from .02 to .98 takes 0.96 x 45 min = 2592 s
  auto e = lofiEngine(70, R"({"env":"lofi","desc":45,"e":{"lofi":{"axis":0.02}}})", nullptr);
  double reachedAt = -1;
  renderTicks(*e, 36000, [&] {
    const AltSnapshot s = e->snapshot();
    if (reachedAt < 0 && s.params[ref::kAxis] >= .98) reachedAt = s.world_now;
  });
  const AltSnapshot s = e->snapshot();
  std::printf("    depth .98 reached at %.1f s (expected ~2592 s); after 3600 s: %.3f\n", reachedAt, s.params[ref::kAxis]);
  CHECK(std::fabs(reachedAt - 2592) < 1);
  CHECK(s.params[ref::kAxis] == .98);
  CHECK(s.playing);  // lo-fi has no session end: the tide goes on

  // a tap holds the descent where it is; another resumes it
  auto h = lofiEngine(71, R"({"env":"lofi","desc":20,"e":{"lofi":{"axis":0.3}}})", nullptr);
  renderTicks(*h, 600);
  h->post(cmd(ALT_CMD_LOFI_HOLD));
  renderTicks(*h, 610);
  const double held = h->snapshot().params[ref::kAxis];
  renderTicks(*h, 1800);
  CHECK(h->snapshot().lo_hold);
  CHECK(h->snapshot().params[ref::kAxis] == held);
  h->post(cmd(ALT_CMD_LOFI_HOLD));
  renderTicks(*h, 2400);
  CHECK(h->snapshot().params[ref::kAxis] > held + .04);  // 60 s at 20 min: +.05
}
