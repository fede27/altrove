// Single-writer event ring that overwrites the oldest entries (ARCHITECTURE §7.4): after hours with
// the screen off the reader simply finds the latest N events. Readers detect laps by sequence.
#pragma once

#include <atomic>
#include <cstdint>
#include <type_traits>

namespace alt {

template <class T, size_t N>
class EventRing {
  static_assert((N & (N - 1)) == 0, "N must be a power of two");
  static_assert(std::is_trivially_copyable_v<T>);

 public:
  void push(const T& v) {
    const uint64_t w = write_.load(std::memory_order_relaxed);
    Slot& s = slots_[w & (N - 1)];
    s.seq.store(0, std::memory_order_relaxed);  // being written
    std::atomic_thread_fence(std::memory_order_release);
    s.value = v;
    s.seq.store(w + 1, std::memory_order_release);
    write_.store(w + 1, std::memory_order_release);
  }

  // Copies events after *cursor into out (oldest first); events overwritten meanwhile are skipped.
  int read(T* out, int cap, uint64_t* cursor) const {
    const uint64_t w = write_.load(std::memory_order_acquire);
    uint64_t c = *cursor;
    if (w - c > N) c = w - N;
    int n = 0;
    while (c < w && n < cap) {
      const Slot& s = slots_[c & (N - 1)];
      if (s.seq.load(std::memory_order_acquire) != c + 1) { ++c; continue; }
      T v = s.value;
      std::atomic_thread_fence(std::memory_order_acquire);
      if (s.seq.load(std::memory_order_relaxed) == c + 1) out[n++] = v;
      ++c;
    }
    *cursor = c;
    return n;
  }

 private:
  struct Slot {
    std::atomic<uint64_t> seq{0};
    T value{};
  };
  Slot slots_[N];
  std::atomic<uint64_t> write_{0};
};

}  // namespace alt
