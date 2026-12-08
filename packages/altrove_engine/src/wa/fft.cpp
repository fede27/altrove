#include "fft.h"

#include <cmath>
#include <numbers>

namespace alt::wa {

RealFFT::RealFFT(int n) : n_(n), h_(n / 2), tw_(n / 4 > 0 ? n / 4 : 1), rtw_(n / 2 + 1), rev_(n / 2), buf_(n / 2) {
  const double pi = std::numbers::pi;
  for (int k = 0; k < static_cast<int>(tw_.size()); ++k)
    tw_[k] = std::polar(1.0f, static_cast<float>(-2 * pi * k / h_));
  for (int k = 0; k < h_; ++k)
    rtw_[k] = std::polar(1.0f, static_cast<float>(-2 * pi * k / n_));
  int bits = 0;
  while ((1 << bits) < h_) ++bits;
  for (int i = 0; i < h_; ++i) {
    int r = 0;
    for (int b = 0; b < bits; ++b) if (i & (1 << b)) r |= 1 << (bits - 1 - b);
    rev_[i] = r;
  }
}

void RealFFT::complexFFT(std::complex<float>* a, bool inv) const {
  const int n = h_;
  for (int i = 0; i < n; ++i) if (i < rev_[i]) std::swap(a[i], a[rev_[i]]);
  for (int len = 2; len <= n; len <<= 1) {
    const int half = len / 2, step = n / len;
    for (int i = 0; i < n; i += len) {
      for (int j = 0; j < half; ++j) {
        // twiddle index j*step covers [0, n/2), exactly the range stored in tw_.
        std::complex<float> w = tw_[j * step];
        if (inv) w = std::conj(w);
        const std::complex<float> u = a[i + j], v = a[i + j + half] * w;
        a[i + j] = u + v;
        a[i + j + half] = u - v;
      }
    }
  }
}

void RealFFT::forward(const float* in, std::complex<float>* out) {
  auto* z = buf_.data();
  for (int k = 0; k < h_; ++k) z[k] = {in[2 * k], in[2 * k + 1]};
  complexFFT(z, false);
  out[0] = {z[0].real() + z[0].imag(), 0};
  out[h_] = {z[0].real() - z[0].imag(), 0};
  for (int k = 1; k < h_; ++k) {
    const std::complex<float> a = z[k], b = std::conj(z[h_ - k]);
    const std::complex<float> e = 0.5f * (a + b), o = std::complex<float>(0, -0.5f) * (a - b);
    out[k] = e + rtw_[k] * o;
  }
}

void RealFFT::inverse(const std::complex<float>* in, float* out) {
  auto* z = buf_.data();
  for (int k = 0; k < h_; ++k) {
    const std::complex<float> a = in[k], b = std::conj(in[h_ - k]);
    const std::complex<float> e = 0.5f * (a + b), o = 0.5f * (a - b) * std::conj(rtw_[k]);
    z[k] = e + std::complex<float>(0, 1) * o;
  }
  complexFFT(z, true);
  const float s = 1.0f / h_;
  for (int k = 0; k < h_; ++k) { out[2 * k] = z[k].real() * s; out[2 * k + 1] = z[k].imag() * s; }
}

}  // namespace alt::wa
