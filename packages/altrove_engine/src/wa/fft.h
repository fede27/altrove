// Real FFT (power-of-two sizes) used by the wavetables and the partitioned convolver.
// Plain radix-2 with precomputed twiddles; swap for pffft if profiling asks for it.
#pragma once

#include <complex>
#include <vector>

namespace alt::wa {

class RealFFT {
 public:
  explicit RealFFT(int n);  // n = real length, power of two >= 4
  int size() const { return n_; }

  // in: n reals -> out: n/2+1 complex bins (unnormalised).
  void forward(const float* in, std::complex<float>* out);
  // in: n/2+1 complex bins -> out: n reals, scaled by 1/n (so inverse(forward(x)) == x).
  void inverse(const std::complex<float>* in, float* out);

 private:
  void complexFFT(std::complex<float>* a, bool inv) const;

  int n_, h_;
  std::vector<std::complex<float>> tw_;    // twiddles for the n/2 complex FFT
  std::vector<std::complex<float>> rtw_;   // twiddles for the real post-processing
  std::vector<int> rev_;
  std::vector<std::complex<float>> buf_;
};

}  // namespace alt::wa
