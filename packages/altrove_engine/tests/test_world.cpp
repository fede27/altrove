// Level A (dreams) and level B (player traces) fidelity of the native world against the reference.
#include <cmath>
#include <cstdlib>
#include <memory>
#include <cstdio>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <vector>

#include "core/json.h"
#include "engine/engine.h"
#include "test.h"

using namespace alt;

namespace {

std::string readFile(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

struct Recorder final : TraceSink {
  struct Call { int64_t k; std::string fn; std::vector<double> args; };
  std::vector<Call> calls;
  void call(int64_t k, const char* fn, const double* a, int n) override { calls.push_back({k, fn, std::vector<double>(a, a + n)}); }
};

AltCommand cmd(int type, int a = 0, int b = 0, double value = 0) {
  AltCommand c{};
  c.type = type; c.a = a; c.b = b; c.value = value;
  return c;
}

void renderUntilTick(Engine& e, int64_t ticks) {
  float buf[2 * wa::kQ];
  while (e.world().tickIndex() < ticks) e.render(buf, wa::kQ);
}

bool close(double a, double b) { return std::fabs(a - b) <= 1e-9 * std::max(1.0, std::fabs(b)); }

// The bank of the harness' start({bank:true}): the players only need it to exist (the traces
// record their calls, which use dice before and after touching the buffers).
const LofiBank* testBank() {
  static std::unique_ptr<LofiBank> bank = [] { Rng r(0xBA4C0001u); return LofiBank::build(r); }();
  return bank.get();
}

}  // namespace

TEST(world_traces_match_reference) {
  const auto index = json::parse(readFile(std::string(ALTROVE_GOLDEN_DIR) + "/traces/index.json"));
  const char* only = std::getenv("ALTROVE_TRACE");
  for (const auto& entry : index.arr) {
    const std::string name = entry.str;
    if (only && name.find(only) == std::string::npos) continue;
    const auto g = json::parse(readFile(std::string(ALTROVE_GOLDEN_DIR) + "/traces/" + name + ".json"));
    EngineOptions o;
    o.diceSeed = static_cast<uint32_t>(g["diceSeed"].num);
    o.worker = false;
    o.controlOnly = true;
    Engine e(48000, o);
    Recorder rec;
    e.world().setTrace(&rec);
    if (g["bank"].b) e.world().setBank(testBank());
    uint32_t hashes[ref::kEnvCount];
    for (int i = 0; i < ref::kEnvCount; ++i) hashes[i] = static_cast<uint32_t>(g["seedHashes"][i].num);
    e.loadState(g["state"].str, hashes);
    {
      AltCommand gc = cmd(ALT_CMD_SET_GUEST, static_cast<int>(static_cast<int64_t>(g["guest"]["lo"].num)), static_cast<int>(static_cast<int64_t>(g["guest"]["hi"].num)));
      const auto& tx = g["guest"]["text"];
      gc.text_len = static_cast<int32_t>(std::min<size_t>(tx.size(), 64));
      for (int i = 0; i < gc.text_len; ++i) gc.text[i] = static_cast<uint16_t>(tx[i].num);
      e.post(gc);
    }
    e.post(cmd(ALT_CMD_PLAY, 1));
    renderUntilTick(e, static_cast<int64_t>(g["ticks"].num));

    const auto& calls = g["calls"].arr;
    size_t matched = 0;
    const size_t n = std::min(calls.size(), rec.calls.size());
    for (; matched < n; ++matched) {
      const auto& want = calls[matched];
      const auto& got = rec.calls[matched];
      bool ok = static_cast<int64_t>(want[0].num) == got.k && want[1].str == got.fn && want[2].size() == got.args.size();
      for (size_t a = 0; ok && a < got.args.size(); ++a) ok = close(got.args[a], want[2][a].num);
      if (!ok) {
        std::string w = "reference: tick " + std::to_string(static_cast<int64_t>(want[0].num)) + " " + want[1].str + "(";
        for (const auto& x : want[2].arr) w += std::to_string(x.num) + " ";
        std::string h = "native:    tick " + std::to_string(got.k) + " " + got.fn + "(";
        for (double x : got.args) h += std::to_string(x) + " ";
        alttest::fail(__FILE__, __LINE__, name + " diverges at call " + std::to_string(matched) + "\n      " + w + ")\n      " + h + ")");
        break;
      }
    }
    std::printf("    %-28s %zu/%zu calls identical (native %zu)\n", name.c_str(), matched, calls.size(), rec.calls.size());
    if (matched == n && calls.size() != rec.calls.size()) alttest::fail(__FILE__, __LINE__, name + ": call count differs");
    const AltSnapshot s = e.snapshot();
    const auto& fin = g["final"];
    CHECK(close(s.elapsed, fin["elapsed"].num));
    CHECK_EQ(s.playing != 0, fin["running"].b);
    CHECK(close(s.age, fin["age"].num));
  }
}

TEST(world_dreams_match_reference) {
  const auto hr = json::parse(readFile(std::string(ALTROVE_GOLDEN_DIR) + "/hash_rng.json"));
  std::map<std::string, uint32_t> hashOf;
  for (const auto& w : hr["words"].arr) hashOf[w["word"].str] = static_cast<uint32_t>(w["hash"].num);
  const auto dreams = json::parse(readFile(std::string(ALTROVE_GOLDEN_DIR) + "/dreams.json"));

  EngineOptions o;
  o.worker = false;
  o.controlOnly = true;
  Engine e(48000, o);
  uint32_t hashes[ref::kEnvCount] = {};
  e.loadState("", hashes);
  float buf[2 * wa::kQ];
  int compared = 0;
  for (int env : {ref::kTerminal, ref::kMare, ref::kSolaris, ref::kGiardino}) {
    e.post(cmd(ALT_CMD_SWITCH_ENV, env));
    for (const auto& d : dreams["envs"][ref::kEnvKeys[env]].arr) {
      const std::string seed = d["seed"].str;
      AltCommand c = cmd(ALT_CMD_SET_SEED, env);
      c.time = hashOf.count(seed) ? hashOf[seed] : 0;
      const std::u16string u = json::utf8ToUtf16(seed);
      c.text_len = static_cast<int32_t>(u.size());
      for (size_t i = 0; i < u.size() && i < 64; ++i) c.text[i] = u[i];
      e.post(c);
      e.render(buf, wa::kQ);
      const AltSnapshot s = e.snapshot();
      CHECK_EQ(s.mode_index, static_cast<int>(d["modeIndex"].num));
      CHECK_EQ(static_cast<size_t>(s.orb_count), d["V"].size());
      for (size_t i = 0; i < d["V"].size() && i < ALT_MAX_ORBS; ++i) {
        const auto& v = d["V"][i];
        CHECK(close(s.orb_period[i], v["period"].num));
        CHECK(close(s.orb_note[i], v["note"].num));
        CHECK(close(s.orb_pan[i], v["pan"].num));
        CHECK_EQ(s.orb_bell[i] != 0, v["bell"].b);
        CHECK(close(s.orb_bx[i], v["bx"].num));
        CHECK(close(s.orb_bp[i], v["bp"].num));
        ++compared;
      }
    }
  }
  CHECK(compared > 200);
}

TEST(world_state_json_roundtrip_and_take) {
  State s = State::defaults();
  // take(): wrong types and unknown keys are ignored; known keys are copied.
  s.merge(R"({"env":"mare","vol":0.4,"aging":"no","session":25,"e":{"terminal":{"fog":0.9,"bogus":1,"seed":"città"},"solaris":{"cycle":false}}})");
  CHECK_EQ(s.env, static_cast<int>(ref::kMare));
  CHECK(close(s.vol, 0.4));
  CHECK(s.aging);
  CHECK_EQ(s.session, 25);
  CHECK(close(s.e[ref::kTerminal].p[ref::kFog], 0.9));
  CHECK(!s.e[ref::kSolaris].cycle);
  CHECK(json::utf16ToUtf8(s.seed(ref::kTerminal)) == "città");
  State t = State::defaults();
  t.merge(s.toJson());
  CHECK(t.toJson() == s.toJson());
}
