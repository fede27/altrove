// Lock-free single-producer / single-consumer ring of trivially copyable items.
#pragma once

#include <array>
#include <atomic>
#include <cstddef>
#include <type_traits>

namespace alt {

template <class T, size_t N>
class SpscRing {
  static_assert((N & (N - 1)) == 0, "N must be a power of two");
  static_assert(std::is_trivially_copyable_v<T>);

 public:
  bool push(const T& v) {
    const size_t w = write_.load(std::memory_order_relaxed);
    if (w - read_.load(std::memory_order_acquire) == N) return false;
    items_[w & (N - 1)] = v;
    write_.store(w + 1, std::memory_order_release);
    return true;
  }

  bool pop(T& v) {
    const size_t r = read_.load(std::memory_order_relaxed);
    if (r == write_.load(std::memory_order_acquire)) return false;
    v = items_[r & (N - 1)];
    read_.store(r + 1, std::memory_order_release);
    return true;
  }

 private:
  std::array<T, N> items_{};
  alignas(64) std::atomic<size_t> write_{0};
  alignas(64) std::atomic<size_t> read_{0};
};

// Single-writer snapshot publication (seqlock). Readers retry while a write is in progress.
template <class T>
class Seqlock {
  static_assert(std::is_trivially_copyable_v<T>);

 public:
  void write(const T& v) {
    const unsigned s = seq_.load(std::memory_order_relaxed);
    seq_.store(s + 1, std::memory_order_relaxed);
    std::atomic_thread_fence(std::memory_order_release);
    copy(data_, v);
    std::atomic_thread_fence(std::memory_order_release);
    seq_.store(s + 2, std::memory_order_release);
  }

  T read() const {
    T out;
    for (;;) {
      const unsigned s0 = seq_.load(std::memory_order_acquire);
      if (s0 & 1) continue;
      copy(out, data_);
      std::atomic_thread_fence(std::memory_order_acquire);
      if (seq_.load(std::memory_order_relaxed) == s0) return out;
    }
  }

 private:
  // Byte-wise volatile copy: the torn reads a seqlock tolerates must not be optimised away.
  static void copy(T& dst, const T& src) {
    auto* d = reinterpret_cast<volatile unsigned char*>(&dst);
    auto* s = reinterpret_cast<const volatile unsigned char*>(&src);
    for (size_t i = 0; i < sizeof(T); ++i) d[i] = s[i];
  }

  std::atomic<unsigned> seq_{0};
  T data_{};
};

}  // namespace alt
