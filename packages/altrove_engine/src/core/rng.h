// Bit-exact ports of the reference hash() and rng() (L255-L256).
#pragma once

#include <cstddef>
#include <cstdint>

#include "js_math.h"

namespace alt {

// hash(str): operates on UTF-16 code units, exactly like charCodeAt().
inline uint32_t hashUtf16(const char16_t* s, size_t n) {
  uint32_t h = 1779033703u ^ static_cast<uint32_t>(n);
  for (size_t i = 0; i < n; ++i) {
    h = static_cast<uint32_t>(imul(static_cast<int32_t>(h ^ s[i]), static_cast<int32_t>(3432918353u)));
    h = (h << 13) | (h >> 19);
  }
  h = static_cast<uint32_t>(imul(static_cast<int32_t>(h ^ (h >> 16)), static_cast<int32_t>(2246822507u)));
  h = static_cast<uint32_t>(imul(static_cast<int32_t>(h ^ (h >> 13)), static_cast<int32_t>(3266489909u)));
  return h ^ (h >> 16);
}

// rng(seed): mulberry32. Each call returns a double in [0, 1).
class Rng {
 public:
  Rng() = default;
  explicit Rng(uint32_t seed) : a_(seed) {}
  static Rng fromNumber(double seed) { return Rng(toUint32(seed)); }

  double operator()() {
    a_ = a_ + 0x6D2B79F5u;
    uint32_t t = static_cast<uint32_t>(imul(static_cast<int32_t>(a_ ^ (a_ >> 15)), static_cast<int32_t>(1u | a_)));
    t = (t + static_cast<uint32_t>(imul(static_cast<int32_t>(t ^ (t >> 7)), static_cast<int32_t>(61u | t)))) ^ t;
    return static_cast<double>(t ^ (t >> 14)) / 4294967296.0;
  }

  uint32_t state() const { return a_; }

 private:
  uint32_t a_ = 0;
};

}  // namespace alt
