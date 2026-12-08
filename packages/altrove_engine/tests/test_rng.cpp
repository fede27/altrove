// hash()/rng() must match the reference bit for bit (golden data from tools/reference/golden.mjs).
#include <fstream>
#include <sstream>

#include "core/json.h"
#include "core/rng.h"
#include "test.h"

using namespace alt;

static json::Value loadGolden(const char* name) {
  std::ifstream f(std::string(ALTROVE_GOLDEN_DIR) + "/" + name, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return json::parse(ss.str());
}

static std::u16string units(const json::Value& arr) {
  std::u16string s;
  for (auto& v : arr.arr) s += static_cast<char16_t>(v.num);
  return s;
}

TEST(rng_hash_matches_reference) {
  const auto g = loadGolden("hash_rng.json");
  CHECK(g["words"].size() >= 10);
  for (const auto& w : g["words"].arr) {
    const std::u16string raw = units(w["utf16"]), norm = units(w["normalizedUtf16"]);
    CHECK_EQ(hashUtf16(raw.data(), raw.size()), static_cast<uint32_t>(w["hashRaw"].num));
    CHECK_EQ(hashUtf16(norm.data(), norm.size()), static_cast<uint32_t>(w["hash"].num));
    // UTF-8 round trip of the word gives the same code units the reference hashed.
    CHECK(json::utf8ToUtf16(w["word"].str) == raw);
  }
}

TEST(rng_sequences_match_reference) {
  const auto g = loadGolden("hash_rng.json");
  int compared = 0;
  for (const auto& w : g["words"].arr) {
    const double h = w["hash"].num;
    for (const auto& [offset, seq] : w["rng"].obj) {
      Rng r = Rng::fromNumber(h + std::stod(offset));
      for (const auto& expected : seq.arr) { CHECK(r() == expected.num); ++compared; }
    }
  }
  for (const auto& [seed, seq] : g["fixedStreams"].obj) {
    Rng r = Rng::fromNumber(std::stod(seed));
    for (const auto& expected : seq.arr) { CHECK(r() == expected.num); ++compared; }
  }
  for (const auto& e : g["edge"].arr) {
    Rng r = Rng::fromNumber(e["seed"].num);
    for (const auto& expected : e["rng"].arr) { CHECK(r() == expected.num); ++compared; }
  }
  CHECK(compared > 1000);
}

TEST(json_roundtrip) {
  const std::string src = R"({"a":0.1,"b":[1,2,{"c":"tè 🌙"}],"d":true,"e":null,"f":-1.5e-7})";
  const auto v = json::parse(src);
  CHECK(json::stringify(v) == src);
  CHECK(v["b"][2]["c"].str == "tè 🌙");
}
