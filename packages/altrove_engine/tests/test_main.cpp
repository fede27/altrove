#include <chrono>
#include <cstring>

#include "test.h"

namespace alttest {
std::vector<Case>& registry() { static std::vector<Case> r; return r; }
int failures = 0;
const char* current = "";
}  // namespace alttest

int main(int argc, char** argv) {
  const char* filter = argc > 1 ? argv[1] : nullptr;
  int ran = 0;
  for (auto& c : alttest::registry()) {
    if (filter && !std::strstr(c.name, filter)) continue;
    alttest::current = c.name;
    const int before = alttest::failures;
    const auto t0 = std::chrono::steady_clock::now();
    c.fn();
    const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
    std::printf("%s %s (%.1f ms)\n", alttest::failures == before ? "ok  " : "FAIL", c.name, ms);
    ++ran;
  }
  std::printf("\n%d tests, %d failures\n", ran, alttest::failures);
  return alttest::failures ? 1 : 0;
}
