// Minimal test harness (no external dependencies).
#pragma once

#include <cmath>
#include <cstdio>
#include <functional>
#include <string>
#include <vector>

namespace alttest {

struct Case { const char* name; std::function<void()> fn; };
std::vector<Case>& registry();
extern int failures;
extern const char* current;

struct Register {
  Register(const char* n, std::function<void()> f) { registry().push_back({n, std::move(f)}); }
};

inline void fail(const char* file, int line, const std::string& msg) {
  ++failures;
  std::printf("  FAIL %s (%s:%d): %s\n", current, file, line, msg.c_str());
}

}  // namespace alttest

#define TEST(name) \
  static void name(); \
  static alttest::Register reg_##name(#name, name); \
  static void name()

#define CHECK(cond) \
  do { if (!(cond)) alttest::fail(__FILE__, __LINE__, #cond); } while (0)

#define CHECK_EQ(a, b) \
  do { auto _a = (a); auto _b = (b); if (!(_a == _b)) alttest::fail(__FILE__, __LINE__, std::string(#a " == " #b " (") + std::to_string(_a) + " vs " + std::to_string(_b) + ")"); } while (0)

#define CHECK_NEAR(a, b, tol) \
  do { double _a = (a), _b = (b); if (!(std::fabs(_a - _b) <= (tol))) alttest::fail(__FILE__, __LINE__, std::string(#a " ~ " #b " (") + std::to_string(_a) + " vs " + std::to_string(_b) + ")"); } while (0)
