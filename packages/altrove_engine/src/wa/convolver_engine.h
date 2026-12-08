// Zero-latency, non-uniformly partitioned FFT convolution (uniformly partitioned overlap-save
// stages: 128-frame head, then 2048 and 16384 frame blocks), one channel.
#pragma once

#include <complex>
#include <memory>
#include <vector>

#include "fft.h"

namespace alt::wa {

class PartitionedConvolver {
 public:
  // Copies and scales the impulse response. Not real-time safe (allocates, FFTs).
  PartitionedConvolver(const float* ir, size_t length, float scale);
  // Processes one render quantum (kQ frames). Real-time safe.
  void process(const float* in, float* out);
  void reset();
  size_t length() const { return length_; }

 private:
  struct Stage {
    int block = 0;        // B
    int offset = 0;       // taps offset O (>= B for every stage after the first)
    int parts = 0;        // P
    std::unique_ptr<RealFFT> fft;  // size 2B
    std::vector<std::complex<float>> H;    // P * (B+1)
    std::vector<std::complex<float>> fdl;  // P * (B+1), ring of input spectra
    int fdlPos = 0;
    std::vector<float> prev, cur;          // previous / current input blocks
    int fill = 0;
    long long blockStart = 0;              // absolute frame of cur[0]
    std::vector<float> time;               // 2B scratch
    std::vector<std::complex<float>> acc;  // B+1 scratch
  };

  void runStage(Stage& s);

  size_t length_;
  std::vector<Stage> stages_;
  std::vector<float> ring_;  // output accumulation ring (power of two)
  size_t mask_ = 0;
  long long frame_ = 0;
};

}  // namespace alt::wa
