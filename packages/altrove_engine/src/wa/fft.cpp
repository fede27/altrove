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
        // Explicit complex arithmetic: std::complex operator* may call __mulsc3 (inf/NaN rules).
        const float wr = tw_[j * step].real(), wi = inv ? -tw_[j * step].imag() : tw_[j * step].imag();
        const float xr = a[i + j + half].real(), xi = a[i + j + half].imag();
        const float vr = xr * wr - xi * wi, vi = xr * wi + xi * wr;
        const float ur = a[i + j].real(), ui = a[i + j].imag();
        a[i + j] = {ur + vr, ui + vi};
        a[i + j + half] = {ur - vr, ui - vi};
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
    const float er = 0.5f * (a.real() + b.real()), ei = 0.5f * (a.imag() + b.imag());
    const float orr = 0.5f * (a.imag() - b.imag()), oi = -0.5f * (a.real() - b.real());  // -i/2 * (a - b)
    const float tr = rtw_[k].real(), ti = rtw_[k].imag();
    out[k] = {er + tr * orr - ti * oi, ei + tr * oi + ti * orr};
  }
}

void RealFFT::inverse(const std::complex<float>* in, float* out) {
  auto* z = buf_.data();
  for (int k = 0; k < h_; ++k) {
    const std::complex<float> a = in[k], b = std::conj(in[h_ - k]);
    const float er = 0.5f * (a.real() + b.real()), ei = 0.5f * (a.imag() + b.imag());
    const float dr = 0.5f * (a.real() - b.real()), di = 0.5f * (a.imag() - b.imag());
    const float tr = rtw_[k].real(), ti = -rtw_[k].imag();  // conj
    const float orr = dr * tr - di * ti, oi = dr * ti + di * tr;
    z[k] = {er - oi, ei + orr};  // e + i*o
  }
  complexFFT(z, true);
  const float s = 1.0f / h_;
  for (int k = 0; k < h_; ++k) { out[2 * k] = z[k].real() * s; out[2 * k + 1] = z[k].imag() * s; }
}

}  // namespace alt::wa
