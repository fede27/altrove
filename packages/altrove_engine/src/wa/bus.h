// Audio buses of one render quantum (128 frames, as in Web Audio).
#pragma once

#include <cstdint>
#include <cstring>

namespace alt::wa {

constexpr int kQ = 128;  // render quantum

struct Bus {
  int ch = 1;           // 1 (mono) or 2 (stereo)
  bool silent = true;   // all samples are zero (contents undefined)
  alignas(16) float d[2][kQ];

  void clear() { ch = 1; silent = true; }

  void zero(int channels) {
    ch = channels;
    silent = false;
    std::memset(d[0], 0, sizeof(float) * kQ);
    if (channels > 1) std::memset(d[1], 0, sizeof(float) * kQ);
  }

  // Sums `src` into this bus, applying the "speakers" up-mix (mono -> L=R=M).
  void accumulate(const Bus& src) {
    if (src.silent) return;
    if (silent) {
      ch = src.ch;
      silent = false;
      std::memcpy(d[0], src.d[0], sizeof(float) * kQ);
      if (src.ch > 1) std::memcpy(d[1], src.d[1], sizeof(float) * kQ);
      return;
    }
    if (src.ch > ch) {  // up-mix this bus to stereo first
      std::memcpy(d[1], d[0], sizeof(float) * kQ);
      ch = 2;
    }
    if (ch == 2 && src.ch == 1) {
      for (int i = 0; i < kQ; ++i) { d[0][i] += src.d[0][i]; d[1][i] += src.d[0][i]; }
    } else {
      for (int c = 0; c < ch; ++c)
        for (int i = 0; i < kQ; ++i) d[c][i] += src.d[c][i];
    }
  }

  // Makes this bus stereo (L=R) if it is mono; returns false when silent.
  bool toStereo() {
    if (silent) return false;
    if (ch == 1) { std::memcpy(d[1], d[0], sizeof(float) * kQ); ch = 2; }
    return true;
  }
};

}  // namespace alt::wa
