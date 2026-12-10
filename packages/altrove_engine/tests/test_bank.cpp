// Level A fidelity of the lo-fi instrument bank: every buffer of buildBank() against the
// reference's renderers run with the same noise stream (tools/reference/bank-golden.mjs).
#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "core/json.h"
#include "test.h"
#include "world/lofi_bank.h"

using namespace alt;

TEST(lofi_bank_matches_reference) {
  std::ifstream f(std::string(ALTROVE_GOLDEN_DIR) + "/bank.json", std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  const auto g = json::parse(ss.str());
  Rng noise(static_cast<uint32_t>(g["seed"].num));
  const auto bank = LofiBank::build(noise);
  std::vector<std::pair<std::string, const wa::AudioBuffer*>> got;
  got.push_back({"kick", bank->kick.get()});
  got.push_back({"snare", bank->snare.get()});
  got.push_back({"rim", bank->rim.get()});
  got.push_back({"brush", bank->brush.get()});
  for (int i = 0; i < 3; ++i) got.push_back({"hat" + std::to_string(i), bank->hats[i].get()});
  for (const auto& e : bank->bs) got.push_back({"bass" + std::to_string(e.m), e.b.get()});
  for (size_t i = 0; i < bank->rhS.size(); ++i) {
    got.push_back({"rhS" + std::to_string(bank->rhS[i].m), bank->rhS[i].b.get()});
    got.push_back({"rhH" + std::to_string(bank->rhH[i].m), bank->rhH[i].b.get()});
  }
  for (const auto& e : bank->gt) got.push_back({"gt" + std::to_string(e.m), e.b.get()});
  const auto& want = g["buffers"].arr;
  CHECK_EQ(got.size(), want.size());
  double worst = 0;
  std::string worstName;
  for (size_t i = 0; i < got.size() && i < want.size(); ++i) {
    const auto& w = want[i];
    const wa::AudioBuffer& b = *got[i].second;
    CHECK(got[i].first == w["name"].str);
    CHECK_EQ(b.length, static_cast<int>(w["length"].num));
    CHECK_EQ(b.sampleRate, w["rate"].num);
    const float* x = b.data[0].data();
    double sum = 0, sq = 0, peak = 0;
    for (int k = 0; k < b.length; ++k) { sum += x[k]; sq += static_cast<double>(x[k]) * x[k]; peak = std::max(peak, static_cast<double>(std::fabs(x[k]))); }
    const double rms = std::sqrt(w["sq"].num / b.length);
    double err = std::fabs(std::sqrt(sq / b.length) - rms) / rms;
    err = std::max(err, std::fabs(peak - w["peak"].num) / w["peak"].num);
    for (int k = 0; k < 64; ++k) {
      const int idx = static_cast<int>(std::floor(k * (b.length - 1) / 63.0));
      err = std::max(err, std::fabs(x[idx] - w["samples"][k].num) / w["peak"].num);
    }
    if (err > worst) { worst = err; worstName = got[i].first; }
  }
  std::printf("    %zu buffers, worst relative error %.2e (%s)\n", got.size(), worst, worstName.c_str());
  CHECK(worst < 1e-5);
}
