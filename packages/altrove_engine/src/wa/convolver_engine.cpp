#include "convolver_engine.h"

#include <algorithm>
#include <cstring>

#include "bus.h"

namespace alt::wa {

namespace {
struct StageSpec { int block; int offset; int end; };  // end = -1: to the end of the IR
constexpr StageSpec kSpecs[] = {{128, 0, 2048}, {2048, 2048, 32768}, {16384, 32768, -1}};
}  // namespace

PartitionedConvolver::PartitionedConvolver(const float* ir, size_t length, float scale) : length_(length) {
  size_t maxAhead = kQ;
  for (const auto& sp : kSpecs) {
    if (static_cast<size_t>(sp.offset) >= length) break;
    const size_t end = sp.end < 0 ? length : std::min(length, static_cast<size_t>(sp.end));
    Stage s;
    s.block = sp.block;
    s.offset = sp.offset;
    s.parts = static_cast<int>((end - sp.offset + sp.block - 1) / sp.block);
    s.fft = std::make_unique<RealFFT>(2 * sp.block);
    const int bins = sp.block + 1;
    s.H.assign(static_cast<size_t>(s.parts) * bins, {0, 0});
    s.fdl.assign(static_cast<size_t>(s.parts) * bins, {0, 0});
    s.prev.assign(sp.block, 0);
    s.cur.assign(sp.block, 0);
    s.time.assign(2 * sp.block, 0);
    s.acc.assign(bins, {0, 0});
    std::vector<float> seg(2 * sp.block);
    for (int p = 0; p < s.parts; ++p) {
      std::fill(seg.begin(), seg.end(), 0.0f);
      for (int i = 0; i < sp.block; ++i) {
        const size_t t = static_cast<size_t>(sp.offset) + static_cast<size_t>(p) * sp.block + i;
        if (t < end) seg[i] = ir[t] * scale;
      }
      s.fft->forward(seg.data(), &s.H[static_cast<size_t>(p) * bins]);
    }
    maxAhead = std::max(maxAhead, static_cast<size_t>(sp.offset + 2 * sp.block));
    stages_.push_back(std::move(s));
  }
  size_t ring = 1;
  while (ring < maxAhead + 2 * kQ) ring <<= 1;
  ring_.assign(ring, 0.0f);
  mask_ = ring - 1;
}

void PartitionedConvolver::reset() {
  for (auto& s : stages_) {
    std::fill(s.fdl.begin(), s.fdl.end(), std::complex<float>(0, 0));
    std::fill(s.prev.begin(), s.prev.end(), 0.0f);
    std::fill(s.cur.begin(), s.cur.end(), 0.0f);
    s.fill = 0;
    s.fdlPos = 0;
  }
  std::fill(ring_.begin(), ring_.end(), 0.0f);
}

void PartitionedConvolver::runStage(Stage& s) {
  const int B = s.block, bins = B + 1;
  // Overlap-save input: [previous block, current block].
  std::memcpy(s.time.data(), s.prev.data(), sizeof(float) * B);
  std::memcpy(s.time.data() + B, s.cur.data(), sizeof(float) * B);
  s.fdlPos = (s.fdlPos + s.parts - 1) % s.parts;
  s.fft->forward(s.time.data(), &s.fdl[static_cast<size_t>(s.fdlPos) * bins]);
  std::fill(s.acc.begin(), s.acc.end(), std::complex<float>(0, 0));
  float* acc = reinterpret_cast<float*>(s.acc.data());
  for (int p = 0; p < s.parts; ++p) {
    const float* X = reinterpret_cast<const float*>(&s.fdl[static_cast<size_t>((s.fdlPos + p) % s.parts) * bins]);
    const float* H = reinterpret_cast<const float*>(&s.H[static_cast<size_t>(p) * bins]);
    // Explicit complex multiply-accumulate (vectorisable; no __mulsc3).
    for (int k = 0; k < 2 * bins; k += 2) {
      const float xr = X[k], xi = X[k + 1], hr = H[k], hi = H[k + 1];
      acc[k] += xr * hr - xi * hi;
      acc[k + 1] += xr * hi + xi * hr;
    }
  }
  s.fft->inverse(s.acc.data(), s.time.data());
  // Valid outputs are the last B samples; they belong to absolute frames blockStart + offset + i.
  const long long base = s.blockStart + s.offset;
  for (int i = 0; i < B; ++i) ring_[static_cast<size_t>(base + i) & mask_] += s.time[B + i];
  std::swap(s.prev, s.cur);
}

void PartitionedConvolver::process(const float* in, float* out) {
  for (auto& s : stages_) {
    if (s.fill == 0) s.blockStart = frame_;
    std::memcpy(s.cur.data() + s.fill, in, sizeof(float) * kQ);
    s.fill += kQ;
    if (s.fill == s.block) { runStage(s); s.fill = 0; }
  }
  for (int i = 0; i < kQ; ++i) {
    float& r = ring_[static_cast<size_t>(frame_ + i) & mask_];
    out[i] = r;
    r = 0;
  }
  frame_ += kQ;
}

}  // namespace alt::wa
