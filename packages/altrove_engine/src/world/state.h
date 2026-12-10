// S, the persisted state of the reference (L237-L244), as a plain struct so the audio thread can
// publish copies of it lock-free. JSON in and out keeps the 'tdn-v2' structure.
#pragma once

#include <cstdint>
#include <string>

#include "gen/ref_tables.h"

namespace alt {

struct EnvState {
  double p[ref::kKeyCount] = {};     // numeric params (only the keys present in S.e[env] matter)
  bool has[ref::kKeyCount] = {};
  bool cycle = false;                // Solaris only
  char16_t seed[64] = {};            // raw seed as typed (UTF-16), at most 60 code units in the UI
  int seedLen = 0;
};

struct State {
  int env = ref::kTerminal;
  double vol = 0.75, age = 0.06;
  bool aging = true, drift = true;
  int session = 50, desc = 45;
  EnvState e[ref::kEnvCount];

  static State defaults();
  // take(S, json) as the reference does: only keys that exist with the same JS type are copied.
  void merge(const std::string& json);
  std::string toJson() const;

  double get(int env, int key) const;  // key == ref::kCardKeyAge reads S.age (getV, L251)
  void set(int env, int key, double v);
  std::u16string seed(int env) const { return std::u16string(e[env].seed, e[env].seedLen); }
  void setSeed(int env, const char16_t* s, int n);
};

}  // namespace alt
