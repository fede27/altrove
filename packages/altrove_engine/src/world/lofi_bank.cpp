#include "world/lofi_bank.h"

#include <algorithm>
#include <cmath>

#include "core/js_math.h"

namespace alt {
namespace bank {
namespace {

constexpr double kPi = 3.141592653589793;
constexpr double TW = kPi * 2;

// Float32Array stores round each value; the running filter state stays a double, as in JS.
void lp1(std::vector<float>& x, double fc, double sr) {
  const double a = std::exp(-TW * fc / sr);
  double y = 0;
  for (float& v : x) { y = (1 - a) * v + a * y; v = static_cast<float>(y); }
}

void hp1(std::vector<float>& x, double fc, double sr) {
  const double a = std::exp(-TW * fc / sr);
  double y = 0, p = 0;
  for (float& s : x) { const double v = s; y = a * (y + v - p); p = v; s = static_cast<float>(y); }
}

std::vector<float>& norm(std::vector<float>& x, double pk) {
  double m = 0;
  for (float v : x) m = std::max(m, static_cast<double>(std::fabs(v)));
  const double k = m != 0 ? pk / m : 1;
  for (float& v : x) v = static_cast<float>(v * k);
  return x;
}

std::vector<float>& tailFade(std::vector<float>& x, double sr) {
  const int len = static_cast<int>(x.size());
  const int n = std::min(len, static_cast<int>(std::floor(sr * .06)));
  for (int i = 0; i < n; ++i) x[len - 1 - i] = static_cast<float>(x[len - 1 - i] * (static_cast<double>(i) / n));
  return x;
}

}  // namespace

// Rhodes: tine + tonebar, inharmonic cantilever modes, asymmetric pickup, felt hammer thump.
std::vector<float> rRhodes(double f, double vel, double sr, Rng& R) {
  const double tau = std::min(6.0, std::max(1.4, 4.5 * std::pow(110 / f, .45)));
  const int N = static_cast<int>(std::floor(sr * std::min(7.0, tau * 3 + .5)));
  std::vector<float> x(N);
  const double ny = sr * .45;
  const double all[5][4] = {{1, vel, tau, 0},
                            {1.0011, .06 * vel, tau * 1.3, 1.1},
                            {2, .07 * vel, tau * .3, .4},
                            {6.27, vel * (.1 + .28 * vel) * (f > 700 ? .5 : 1), .03 + .04 * std::sqrt(220 / f), .9},
                            {17.55, .07 * vel * vel, .011, 2.1}};
  double C[5], S[5], CW[5], SW[5], Am[5], Kd[5];
  int n = 0;
  for (const auto& p : all) {
    if (!(p[0] * f < ny)) continue;
    const double w = TW * p[0] * f / sr;
    CW[n] = std::cos(w); SW[n] = std::sin(w); C[n] = std::cos(p[3]); S[n] = std::sin(p[3]);
    Am[n] = p[1]; Kd[n] = std::exp(-1 / (p[2] * sr));
    ++n;
  }
  const double K = 2.2, OF = .28, t0 = std::tanh(K * OF), G = K * (1 - t0 * t0);
  const double ka = std::exp(-1 / (.0007 * sr)), kt = std::exp(-1 / (.004 * sr));
  double th = 0, at = 1, tm = .05 * vel;
  for (int i = 0; i < N; ++i) {
    double s = 0;
    for (int k = 0; k < n; ++k) {
      const double c = C[k], q = S[k];
      s += Am[k] * q;
      C[k] = c * CW[k] - q * SW[k];
      S[k] = q * CW[k] + c * SW[k];
      Am[k] *= Kd[k];
    }
    at *= ka;
    s *= 1 - at;
    double u = K * (s + OF);
    u = u > 3 ? 3 : u < -3 ? -3 : u;
    const double y = (u * (27 + u * u) / (27 + 9 * u * u) - t0) / G;
    if (tm > 1e-5) { th = .8 * th + .2 * (R() * 2 - 1) * tm; tm *= kt; }
    else th *= .8;
    x[i] = static_cast<float>(y + th);
  }
  lp1(x, 2500 + 4000 * vel, sr);
  lp1(x, 3500 + 4000 * vel, sr);
  hp1(x, 30, sr);
  return tailFade(x, sr);
}

// Karplus-Strong with a fractional delay; S sets how quickly the highs die.
std::vector<float> rPluck(double f, double sr, double dur, double tau, double S, double excLp, double noise, double pos, Rng& R) {
  const int N = static_cast<int>(std::floor(sr * dur));
  std::vector<float> y(N);
  const double D = sr / f - S;
  const int L0 = static_cast<int>(std::max(2.0, jsRound(sr / f)));
  const double g = std::exp(-1 / (f * tau));
  std::vector<float> e(L0);
  for (int i = 0; i < L0; ++i) {
    const double base = std::pow(std::sin(kPi * i / L0), 1.5) * (1 - noise);
    e[i] = static_cast<float>(base + (R() * 2 - 1) * noise);
  }
  if (pos != 0) {
    const int q = static_cast<int>(std::max(1.0, jsRound(L0 * pos)));
    const std::vector<float> c = e;
    for (int i = q; i < L0; ++i) e[i] = static_cast<float>(static_cast<double>(c[i]) - c[i - q]);
  }
  lp1(e, excLp, sr);
  double m = 0;
  for (float v : e) m += v;
  m /= L0;
  for (int i = 0; i < L0; ++i) e[i] = static_cast<float>(e[i] - m);
  const int Di = static_cast<int>(std::floor(D));
  const double fr = D - Di, g0 = g * (1 - S), g1 = g * S;
  for (int n = 0; n < N; ++n) {
    double v = n < L0 ? e[n] : 0;
    const int i0 = n - Di - 1;
    if (i0 >= 1) {
      const double za = y[i0] * fr + y[i0 + 1] * (1 - fr), zb = y[i0 - 1] * fr + y[i0] * (1 - fr);
      v += g0 * za + g1 * zb;
    }
    y[n] = static_cast<float>(v);
  }
  return y;
}

std::vector<float> rBass(double f, double sr, Rng& R) {
  const double tau = 2.4 * std::pow(55 / f, .3);
  std::vector<float> y = rPluck(f, sr, 3.6, tau, .5, 700, .12, .22, R);
  const int n = static_cast<int>(y.size());
  norm(y, 1);
  double ph = 0;
  const double w = TW * f / sr, k = std::exp(-1 / (tau * .9 * sr));
  double a = .35;
  for (int i = 0; i < n; ++i) {
    y[i] = static_cast<float>(y[i] + a * std::sin(ph) * std::min(1.0, i / (sr * .006)));
    ph += w;
    a *= k;
  }
  for (int i = 0; i < n; ++i) y[i] = static_cast<float>(std::tanh(1.6 * y[i]) / 1.6);
  lp1(y, 1100, sr);
  lp1(y, 1600, sr);
  hp1(y, 25, sr);
  return tailFade(norm(y, .8), sr);
}

std::vector<float> rGuitar(double f, double sr, Rng& R) {
  const double tau = 1.6 * std::pow(220 / f, .35);
  std::vector<float> y = rPluck(f, sr, 3.2, tau, .38, 3200, .35, .16, R);
  hp1(y, 90, sr);
  lp1(y, 2600, sr);
  lp1(y, 4200, sr);
  for (float& v : y) v = static_cast<float>(std::tanh(1.2 * v));
  return tailFade(norm(y, .7), sr);
}

std::vector<float> rKick(double sr, Rng& R) {
  const int N = static_cast<int>(std::floor(sr * .7));
  std::vector<float> x(N), c(static_cast<size_t>(std::floor(sr * .02)));
  double ph = 0;
  for (int i = 0; i < N; ++i) {
    const double t = i / sr, fq = 48 + 72 * std::exp(-t / .032);
    ph += TW * fq / sr;
    x[i] = static_cast<float>(std::sin(ph) * std::exp(-t / .26) * (1 - std::exp(-t / .0012)));
  }
  for (size_t i = 0; i < c.size(); ++i) c[i] = static_cast<float>((R() * 2 - 1) * std::exp(-static_cast<double>(i) / sr / .0025));
  lp1(c, 4500, sr);
  for (size_t i = 0; i < c.size(); ++i) x[i] = static_cast<float>(x[i] + .22 * c[i]);
  for (int i = 0; i < N; ++i) x[i] = static_cast<float>(std::tanh(1.5 * x[i]) / std::tanh(1.5));
  return tailFade(norm(x, .95), sr);
}

std::vector<float> rSnare(double sr, Rng& R) {
  const int N = static_cast<int>(std::floor(sr * .55));
  std::vector<float> x(N), w(N);
  for (int i = 0; i < N; ++i) {
    const double t = i / sr;
    x[i] = static_cast<float>((.55 * std::sin(TW * 186 * t) * std::exp(-t / .07) + .3 * std::sin(TW * 334 * t) * std::exp(-t / .045) +
                               .14 * std::sin(TW * 487 * t) * std::exp(-t / .03)) *
                              (1 - std::exp(-t / .0008)));
    w[i] = static_cast<float>((R() * 2 - 1) * std::exp(-t / .14) * (1 - std::exp(-t / .0015)));
  }
  lp1(w, 7000, sr);
  hp1(w, 1400, sr);
  hp1(w, 1400, sr);
  for (int i = 0; i < N; ++i) x[i] = static_cast<float>(std::tanh(1.5 * (x[i] + .9 * w[i])));
  return tailFade(norm(x, .85), sr);
}

std::vector<float> rRim(double sr, Rng& R) {
  const int N = static_cast<int>(std::floor(sr * .22));
  std::vector<float> x(N), n(N);
  for (int i = 0; i < N; ++i) {
    const double t = i / sr;
    x[i] = static_cast<float>(.55 * std::sin(TW * 1660 * t) * std::exp(-t / .007) + .5 * std::sin(TW * 820 * t) * std::exp(-t / .022));
    n[i] = static_cast<float>((R() * 2 - 1) * std::exp(-t / .005));
  }
  hp1(n, 2200, sr);
  for (int i = 0; i < N; ++i) x[i] = static_cast<float>(x[i] + .35 * n[i]);
  return tailFade(norm(x, .75), sr);
}

std::vector<float> rBrush(double sr, Rng& R) {
  const int N = static_cast<int>(std::floor(sr * .8));
  std::vector<float> x(N);
  for (int i = 0; i < N; ++i) {
    const double t = i / sr, env = t < .07 ? std::pow(t / .07, 1.6) : std::exp(-(t - .07) / .17);
    x[i] = static_cast<float>((R() * 2 - 1) * env * (1 + .35 * std::sin(TW * 23 * t)));
  }
  lp1(x, 4800, sr);
  lp1(x, 6000, sr);
  hp1(x, 700, sr);
  return tailFade(norm(x, .6), sr);
}

std::vector<float> rHat(double sr, Rng& R) {
  const int N = static_cast<int>(std::floor(sr * .25));
  std::vector<float> x(N);
  double fs[6] = {205.3, 304.4, 369.6, 522.7, 540, 800};
  for (double& v : fs) v = v * (1 + (R() - .5) * .05);
  const double dc = .028 + R() * .02;
  for (int i = 0; i < N; ++i) {
    const double t = i / sr;
    double s = 0;
    for (double fq : fs) s += std::sin(TW * fq * t) > 0 ? 1 : -1;
    x[i] = static_cast<float>((s / 6 * .7 + (R() * 2 - 1) * .45) * std::exp(-t / dc) * (1 - std::exp(-t / .0004)));
  }
  hp1(x, 6500, sr);
  hp1(x, 6500, sr);
  lp1(x, 12000, sr);
  return tailFade(norm(x, .6), sr);
}

}  // namespace bank

namespace {
std::shared_ptr<wa::AudioBuffer> mk(const std::vector<float>& a, double rate) {
  auto b = wa::AudioBuffer::make(1, static_cast<int>(a.size()), rate);
  std::copy(a.begin(), a.end(), b->data[0].begin());
  return b;
}
}  // namespace

std::unique_ptr<LofiBank> LofiBank::build(Rng& R) {
  const double sr = 32000, sb = 16000;
  auto B = std::make_unique<LofiBank>();
  B->kick = mk(bank::rKick(sr, R), sr);
  B->snare = mk(bank::rSnare(sr, R), sr);
  B->rim = mk(bank::rRim(sr, R), sr);
  B->brush = mk(bank::rBrush(sr, R), sr);
  for (auto& h : B->hats) h = mk(bank::rHat(sr, R), sr);
  for (int m = 28; m <= 55; m += 3) B->bs.push_back({m, mk(bank::rBass(mtof(m), sb, R), sb)});
  for (int m = 45; m <= 84; m += 3) {
    B->rhS.push_back({m, mk(bank::rRhodes(mtof(m), .38, sr, R), sr)});
    B->rhH.push_back({m, mk(bank::rRhodes(mtof(m), .85, sr, R), sr)});
  }
  for (int m = 52; m <= 88; m += 3) B->gt.push_back({m, mk(bank::rGuitar(mtof(m), sr, R), sr)});
  return B;
}

}  // namespace alt
