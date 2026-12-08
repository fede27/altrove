// JavaScript-compatible arithmetic helpers.
//
// The reference is JavaScript; every helper here reproduces the exact JS semantics
// (see docs/ARCHITECTURE.md §6). Composer logic must use these, never the C++ defaults.
#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

namespace alt {

// Math.round: rounds half toward +Infinity (std::round rounds half away from zero).
inline double jsRound(double x) { return std::floor(x + 0.5); }

// The % operator on numbers: result has the sign of the dividend (same as fmod).
inline double jsMod(double a, double b) { return std::fmod(a, b); }

// Math.imul
inline int32_t imul(int32_t a, int32_t b) {
  return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b));
}

// ToUint32 of an integral double (seeds such as hash(...)+53 may exceed 2^32).
inline uint32_t toUint32(double v) {
  const double two32 = 4294967296.0;
  double m = std::fmod(std::trunc(v), two32);
  if (m < 0) m += two32;
  return static_cast<uint32_t>(m);
}

// Reference helpers (L257-L260).
inline double mtof(double m) { return 440.0 * std::pow(2.0, (m - 69.0) / 12.0); }
inline double clampParam(double v) { return std::min(.98, std::max(.02, v)); }
inline double sm(double a, double b, double x) {
  const double u = std::min(1.0, std::max(0.0, (x - a) / (b - a)));
  return u * u * (3 - 2 * u);
}

}  // namespace alt
