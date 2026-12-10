#include "nodes.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <numbers>

#include "context.h"

namespace alt::wa {

namespace {
constexpr double kPi = std::numbers::pi;
inline double pow10(double x) { return std::pow(10.0, x); }
}  // namespace

std::shared_ptr<AudioBuffer> AudioBuffer::make(int channels, int length, double sampleRate) {
  auto b = std::make_shared<AudioBuffer>();
  b->channels = channels;
  b->length = length;
  b->sampleRate = sampleRate;
  for (int c = 0; c < channels; ++c) b->data[c].assign(static_cast<size_t>(length), 0.0f);
  return b;
}

// ---------------------------------------------------------------------------------------
void Node::link(Node* n, AudioParam* p) {
  if (nOuts == kMaxOuts) { if (ctx) ctx->noteDroppedEdge(); return; }
  outs[nOuts++] = {n, p};
  if (p) p->addInput();
  if (n) ++n->nIn;
  if (ctx) ctx->noteEdge(this, n, p);
}

// audio_utilities::TimeToSampleFrame: rounds at 1024x the rate first, so that k / Fs * Fs gives k back.
int64_t timeToSampleFrame(double time, double sampleRate, Rounding mode) {
  constexpr double kOversample = 1024;
  double frame = std::round(std::max(0.0, time) * sampleRate * kOversample) / kOversample;
  frame = mode == Rounding::Nearest ? std::round(frame) : mode == Rounding::Down ? std::floor(frame) : std::ceil(frame);
  return static_cast<int64_t>(frame);
}

void ScheduledSource::start(double when) {
  startTime = when;
  startFrame = timeToSampleFrame(when, ctx->sampleRate(), Rounding::Up);
}

void ScheduledSource::stop(double when) {
  stopFrame = timeToSampleFrame(when, ctx->sampleRate(), Rounding::Up);
}

// --- Culling: skipped nodes keep their automation and phase running -------------------
void Node::skip(Context&) { in.clear(); }

void GainNode::skip(Context& c) {
  float v;
  gain.process(c.currentFrame(), c.scratch(0), v);
  in.clear();
}

void BiquadNode::skip(Context& c) {
  float v;
  const int64_t f0 = c.currentFrame();
  frequency.process(f0, c.scratch(0), v);
  Q.process(f0, c.scratch(0), v);
  gain.process(f0, c.scratch(0), v);
  detune.process(f0, c.scratch(0), v);
  resetState();  // the filter restarts from rest when its output is needed again
  in.clear();
}

void StereoPannerNode::skip(Context& c) {
  float v;
  pan.process(c.currentFrame(), c.scratch(0), v);
  in.clear();
}

void OscillatorNode::skip(Context& c) {
  const int64_t f0 = c.currentFrame();
  float fc, dc;
  const float* fv = frequency.process(f0, c.scratch(0), fc);
  const float* dv = detune.process(f0, c.scratch(1), dc);
  if (f0 + kQ <= startFrame || f0 >= stopFrame) return;
  started_ = true;
  const float f = (fv ? fv[0] : fc) * std::exp2((dv ? dv[0] : dc) / 1200);
  const unsigned size = wave_->size();
  index_ += static_cast<double>(kQ) * f * wave_->rateScale();
  index_ -= std::floor(index_ / size) * size;
}

void BufferSourceNode::skip(Context& c) {
  const int64_t f0 = c.currentFrame();
  float pr, dt;
  playbackRate.process(f0, c.scratch(0), pr);
  detune.process(f0, c.scratch(1), dt);
  if (!buffer || finished_ || f0 + kQ <= startFrame || f0 >= stopFrame) return;
  if (!started_) { started_ = true; index_ = offsetIndex_; }
  index_ += kQ * (buffer->sampleRate / c.sampleRate() * pr * std::pow(2.0, static_cast<double>(dt / 1200)));
  if (loop && index_ >= buffer->length) index_ = std::fmod(index_, static_cast<double>(buffer->length));
  else if (!loop && index_ >= buffer->length) finished_ = true;
}

// --- Gain -------------------------------------------------------------------------------
void GainNode::process(Context& c, Bus& out) {
  float gc;
  const float* gv = gain.process(c.currentFrame(), c.scratch(0), gc);
  if (in.silent || (!gv && gc == 0)) { out.clear(); in.clear(); return; }
  out.ch = in.ch;
  out.silent = false;
  for (int ch = 0; ch < in.ch; ++ch) {
    const float* x = in.d[ch];
    float* y = out.d[ch];
    if (gv) for (int i = 0; i < kQ; ++i) y[i] = x[i] * gv[i];
    else for (int i = 0; i < kQ; ++i) y[i] = x[i] * gc;
  }
  in.clear();
}

// --- Biquad (Chromium platform/audio/biquad.cc formulas) ------------------------------
void BiquadNode::coefficients(double f, double q, double g, double det, double* co) const {
  const double nyq = 0.5 * ctx->sampleRate();
  double fr = f / nyq;
  if (det != 0) fr *= std::exp2(det / 1200);
  auto norm = [co](double b0, double b1, double b2, double a0, double a1, double a2) {
    const double inv = 1 / a0;
    co[0] = b0 * inv; co[1] = b1 * inv; co[2] = b2 * inv; co[3] = a1 * inv; co[4] = a2 * inv;
  };
  switch (type) {
    case BiquadType::Lowpass: {
      const double cutoff = std::clamp(fr, 0.0, 1.0);
      if (cutoff == 1) { norm(1, 0, 0, 1, 0, 0); break; }
      if (cutoff <= 0) { norm(0, 0, 0, 1, 0, 0); break; }
      const double res = pow10(q / 20);
      const double th = kPi * cutoff, alpha = std::sin(th) / (2 * res), cw = std::cos(th), beta = (1 - cw) / 2;
      norm(beta, 2 * beta, beta, 1 + alpha, -2 * cw, 1 - alpha);
      break;
    }
    case BiquadType::Highpass: {
      const double cutoff = std::clamp(fr, 0.0, 1.0);
      if (cutoff == 1) { norm(0, 0, 0, 1, 0, 0); break; }
      if (cutoff <= 0) { norm(1, 0, 0, 1, 0, 0); break; }
      const double res = pow10(q / 20);
      const double th = kPi * cutoff, alpha = std::sin(th) / (2 * res), cw = std::cos(th), beta = (1 + cw) / 2;
      norm(beta, -2 * beta, beta, 1 + alpha, -2 * cw, 1 - alpha);
      break;
    }
    case BiquadType::Bandpass: {
      const double fq = std::max(0.0, fr), qq = std::max(0.0, q);
      if (fq > 0 && fq < 1) {
        if (qq > 0) {
          const double w0 = kPi * fq, alpha = std::sin(w0) / (2 * qq), k = std::cos(w0);
          norm(alpha, 0, -alpha, 1 + alpha, -2 * k, 1 - alpha);
        } else {
          norm(1, 0, 0, 1, 0, 0);
        }
      } else {
        norm(0, 0, 0, 1, 0, 0);
      }
      break;
    }
    case BiquadType::Lowshelf: {
      const double fq = std::clamp(fr, 0.0, 1.0), a = pow10(g / 40);
      if (fq == 1) { norm(a * a, 0, 0, 1, 0, 0); break; }
      if (fq <= 0) { norm(1, 0, 0, 1, 0, 0); break; }
      const double w0 = kPi * fq, s = 1, alpha = 0.5 * std::sin(w0) * std::sqrt((a + 1 / a) * (1 / s - 1) + 2);
      const double k = std::cos(w0), k2 = 2 * std::sqrt(a) * alpha, ap = a + 1, am = a - 1;
      norm(a * (ap - am * k + k2), 2 * a * (am - ap * k), a * (ap - am * k - k2), ap + am * k + k2,
           -2 * (am + ap * k), ap + am * k - k2);
      break;
    }
  }
}

void BiquadNode::resetState() {
  for (int c = 0; c < 2; ++c) x1_[c] = x2_[c] = y1_[c] = y2_[c] = 0;
  ringing_ = false;
  lastCh_ = 1;
}

void BiquadNode::process(Context& c, Bus& out) {
  const int64_t f0 = c.currentFrame();
  float fc, qc, gc, dc;
  const float* fv = frequency.process(f0, c.scratch(0), fc);
  const float* qv = Q.process(f0, c.scratch(1), qc);
  const float* gv = gain.process(f0, c.scratch(2), gc);
  const float* dv = detune.process(f0, c.scratch(3), dc);

  // Chromium runs one kernel per channel of the input's channel count (declOut: enabled
  // connections, silent ones included) and re-initialises all kernels when that count changes,
  // as AudioBasicProcessorHandler does (e.g. when the stereo voices feeding a bus have finished).
  if (lastDecl_ && declOut != lastDecl_) resetState();
  lastDecl_ = declOut;
  if (in.silent && !ringing_) { out.clear(); return; }
  const int ch = std::max(declOut, in.silent ? 1 : in.ch);
  if (!in.silent && in.ch == 1 && ch == 2) std::memcpy(in.d[1], in.d[0], sizeof(float) * kQ);
  lastCh_ = ch;
  out.ch = ch;
  out.silent = false;

  const bool varying = fv || qv || gv || dv;
  double co[5];
  // Per-sample coefficients like Chromium, evaluated exactly every 32 frames and linearly
  // interpolated in between (inaudible on the smooth automation of the reference; see the Chrome golden test).
  constexpr int kStep = 32, kPoints = kQ / kStep + 1;
  double pts[kPoints][5];  // exact coefficients at frames 0, 32, 64, 96, 127 (shared by channels)
  if (!varying) {
    coefficients(fc, qc, gc, dc, co);
  } else {
    for (int p = 0; p < kPoints; ++p) {
      const int i = std::min(kQ - 1, p * kStep);
      coefficients(fv ? fv[i] : fc, qv ? qv[i] : qc, gv ? gv[i] : gc, dv ? dv[i] : dc, pts[p]);
    }
  }

  for (int cc = 0; cc < ch; ++cc) {
    const float* x = in.silent ? nullptr : in.d[cc];
    float* y = out.d[cc];
    double x1 = x1_[cc], x2 = x2_[cc], y1 = y1_[cc], y2 = y2_[cc];
    if (!varying) {
      for (int i = 0; i < kQ; ++i) {
        const float xi = x ? x[i] : 0.0f;
        const float yi = static_cast<float>(co[0] * xi + co[1] * x1 + co[2] * x2 - co[3] * y1 - co[4] * y2);
        y[i] = yi; x2 = x1; x1 = xi; y2 = y1; y1 = yi;
      }
    } else {
      for (int p = 0; p + 1 < kPoints; ++p) {
        const int i0 = p * kStep, i1 = std::min(kQ - 1, i0 + kStep), span = i1 - i0;
        double b0 = pts[p][0], b1 = pts[p][1], b2 = pts[p][2], a1 = pts[p][3], a2 = pts[p][4];
        const double inv = 1.0 / span;
        const double d0 = (pts[p + 1][0] - b0) * inv, d1 = (pts[p + 1][1] - b1) * inv, d2 = (pts[p + 1][2] - b2) * inv,
                     d3 = (pts[p + 1][3] - a1) * inv, d4 = (pts[p + 1][4] - a2) * inv;
        const int end = p + 2 == kPoints ? kQ : i0 + kStep;
        for (int i = i0; i < end; ++i) {
          const float xi = x ? x[i] : 0.0f;
          const float yi = static_cast<float>(b0 * xi + b1 * x1 + b2 * x2 - a1 * y1 - a2 * y2);
          y[i] = yi; x2 = x1; x1 = xi; y2 = y1; y1 = yi;
          b0 += d0; b1 += d1; b2 += d2; a1 += d3; a2 += d4;
        }
      }
    }
    auto flush = [](double v) { return std::fabs(v) < 1e-30 ? 0.0 : v; };
    x1_[cc] = flush(x1); x2_[cc] = flush(x2); y1_[cc] = flush(y1); y2_[cc] = flush(y2);
  }
  if (in.silent) {
    double m = 0;
    for (int cc = 0; cc < ch; ++cc) m = std::max({m, std::fabs(y1_[cc]), std::fabs(y2_[cc])});
    if (m < 1e-10) { resetState(); lastCh_ = ch; }
  } else {
    ringing_ = true;
  }
  in.clear();
}

// --- Oscillator (Chromium oscillator_handler.cc) -------------------------------------
void OscillatorNode::setType(OscType t) {
  type = t;
  wave_ = &ctx->wave(t);
}

namespace {
float doInterpolation(double vri, float incr, unsigned mask, float tif, const float* lower, const float* higher) {
  double sl = 0, sh = 0;
  unsigned r0 = static_cast<unsigned>(vri);
  if (incr >= PeriodicWave::kInterpolate2Point) {
    const double f = static_cast<float>(vri) - r0;
    const unsigned r2 = (r0 + 1) & mask;
    r0 &= mask;
    sh = (1 - f) * higher[r0] + f * higher[r2];
    sl = (1 - f) * lower[r0] + f * lower[r2];
  } else if (incr >= PeriodicWave::kInterpolate3Point) {
    unsigned ri[3];
    for (int k = -1; k <= 1; ++k) ri[k + 1] = (r0 + k) & mask;
    const double t = vri - r0;
    const double a[3] = {0.5 * t * (t - 1), 1 - t * t, 0.5 * t * (t + 1)};
    for (int k = 0; k < 3; ++k) { sl += a[k] * lower[ri[k]]; sh += a[k] * higher[ri[k]]; }
  } else {
    unsigned ri[5];
    for (int k = -2; k <= 2; ++k) ri[k + 2] = (r0 + k) & mask;
    const double t = vri - r0, t2 = t * t;
    const double a[5] = {t * (t2 - 1) * (t - 2) / 24, -t * (t - 1) * (t2 - 4) / 6, (t2 - 1) * (t2 - 4) / 4,
                         -t * (t + 1) * (t2 - 4) / 6, t * (t2 - 1) * (t + 2) / 24};
    for (int k = 0; k < 5; ++k) { sl += a[k] * lower[ri[k]]; sh += a[k] * higher[ri[k]]; }
  }
  return static_cast<float>((1 - tif) * sh + tif * sl);
}

inline float clampFreq(float f, float nyq) { return std::isnan(f) ? nyq : std::clamp(f, -nyq, nyq); }
}  // namespace

void OscillatorNode::process(Context& c, Bus& out) {
  const int64_t f0 = c.currentFrame();
  float fc, dc;
  const float* fv = frequency.process(f0, c.scratch(0), fc);
  const float* dv = detune.process(f0, c.scratch(1), dc);
  if (f0 + kQ <= startFrame || f0 >= stopFrame) { out.clear(); return; }
  int k0 = static_cast<int>(std::max<int64_t>(0, startFrame - f0));
  const int k1 = static_cast<int>(std::min<int64_t>(kQ, stopFrame - f0));
  out.zero(1);
  float* y = out.d[0];
  const unsigned size = wave_->size(), mask = size - 1;
  const double invSize = 1.0 / size;
  const float rs = wave_->rateScale(), nyq = static_cast<float>(0.5 * c.sampleRate());
  double vri = index_;
  // Chromium (OscillatorHandler::Process): in the quantum where the oscillator starts, the
  // sample-accurate phase increments are read from index 0 of the quantum, not from the start
  // frame, so a modulation arrives shifted by the start offset. `incShift` reproduces that.
  bool starting = false;
  if (!started_) {
    started_ = true;
    starting = true;
    // Only a k-rate frequency advances the phase at a sub-sample start ("frequency" is 0 otherwise).
    const float f = (fv || dv) ? 0.0f : clampFreq(fc * std::exp2(dc / 1200), nyq);
    const double sfo = startTime * c.sampleRate() - static_cast<double>(startFrame);
    if (sfo > 0) {
      ++k0;
      vri += (1 - sfo) * f * rs;
    } else if (sfo < 0) {
      vri = -sfo * f * rs;
    }
    vri -= std::floor(vri * invSize) * size;
  }
  // Chromium (OscillatorHandler::Process): in the quantum where the oscillator starts, the
  // sample-accurate phase increments are read from index 0 of the quantum, not from the start
  // frame, so a modulation arrives shifted by the start offset.
  const int incBase = starting ? k0 : 0;
  const int n = std::max(0, k1 - k0);
  const float fsize = static_cast<float>(size), invF = 1.0f / size;
  auto wrapD = [size, invSize](double x) { return x - std::floor(x * invSize) * size; };
  auto wrapF = [fsize, invF](float x) {  // WrapVirtualIndexVector
    const float r = x * invF;
    int f = static_cast<int>(r);
    if (r < static_cast<float>(f)) --f;
    return x - static_cast<float>(f) * fsize;
  };
  // Linear interpolation of the vector kernels: x0 + f*(x1-x0), then between the two tables.
  auto lerp2 = [](unsigned r0, unsigned r1, float fr, float tif, const float* lo, const float* hi) {
    const float h = hi[r0] + fr * (hi[r1] - hi[r0]), l = lo[r0] + fr * (lo[r1] - lo[r0]);
    return h + tif * (l - h);
  };
  if (!fv && !dv) {
    // ProcessKRate
    float f = fc * std::exp2(dc / 1200);
    f = clampFreq(f, nyq);
    const float* lower; const float* higher; float tif;
    wave_->tablesFor(f, lower, higher, tif);
    const float incr = f * rs;
    if (incr >= PeriodicWave::kInterpolate2Point) {
      // ProcessKRateVector (SSE2): four float lanes advanced by 4*incr, re-wrapped each group.
      const int loops = n / 4;
      float lane[4];
      for (int m = 0; m < 4; ++m) lane[m] = wrapF(static_cast<float>(vri + m * static_cast<double>(incr)));
      const float inc4 = 4 * incr;
      for (int g = 0; g < loops; ++g) {
        for (int m = 0; m < 4; ++m) {
          const unsigned r0 = static_cast<unsigned>(static_cast<int>(lane[m])) & mask, r1 = (r0 + 1) & mask;
          const float fr = lane[m] - static_cast<float>(static_cast<int>(r0));
          y[k0 + 4 * g + m] = lerp2(r0, r1, fr, tif, lower, higher);
        }
        for (int m = 0; m < 4; ++m) lane[m] = wrapF(lane[m] + inc4);
      }
      // ProcessKRateScalar for the remainder, from start + k*incr.
      const int kk = 4 * loops;
      double v = wrapD(vri + kk * static_cast<double>(incr));
      for (int k = k0 + kk; k < k1; ++k) {
        unsigned r0 = static_cast<unsigned>(v);
        const float fr = static_cast<float>(v) - r0;
        r0 &= mask;
        const unsigned r1 = (r0 + 1) & mask;
        y[k] = lerp2(r0, r1, fr, tif, lower, higher);
        v = wrapD(v + incr);
      }
      // "Recompute to reduce round-off": the phase advances by n*incr from the quantum's start.
      vri = wrapD(vri + n * static_cast<double>(incr));
    } else {
      for (int k = k0; k < k1; ++k) {
        y[k] = doInterpolation(vri, std::fabs(incr), mask, tif, lower, higher);
        vri = wrapD(vri + incr);
      }
    }
  } else {
    // CalculateSampleAccuratePhaseIncrements, with Chromium's order of float operations.
    float* inc = c.scratch(4);
    float finalScale = rs;
    if (!fv) finalScale *= fc;
    if (dv) {
      const float k1200 = static_cast<float>(1.0 / 1200);
      for (int k = 0; k < kQ; ++k) {
        const float m = std::exp2(dv[k] * k1200);
        inc[k] = fv ? fv[k] * m : m;
      }
    } else {
      finalScale *= std::exp2(dc / 1200);
      for (int k = 0; k < kQ; ++k) inc[k] = fv[k];
    }
    for (int k = 0; k < kQ; ++k) inc[k] = clampFreq(inc[k], nyq) * finalScale;
    const float invRs = 1 / rs;
    // ProcessARateVector: groups of four, double phase sums, one wrap per group.
    const int loops = n / 4;
    int k = k0;
    for (int g = 0; g < loops; ++g, k += 4) {
      float in4[4];
      const float* lo[4]; const float* hi[4]; float tf[4];
      bool big = true;
      for (int m = 0; m < 4; ++m) {
        in4[m] = inc[k + m - incBase];
        big = big && std::fabs(in4[m]) >= PeriodicWave::kInterpolate2Point;
        wave_->tablesFor(invRs * in4[m], lo[m], hi[m], tf[m]);
      }
      if (big) {
        double sum[4];
        sum[0] = in4[0];
        for (int m = 1; m < 4; ++m) sum[m] = sum[m - 1] + in4[m];
        const double idx[4] = {wrapD(vri), wrapD(vri + sum[0]), wrapD(vri + sum[1]), wrapD(vri + sum[2])};
        for (int m = 0; m < 4; ++m) {
          const int i0 = static_cast<int>(idx[m]);
          const float fr = static_cast<float>(idx[m]) - static_cast<float>(i0);
          const unsigned r0 = static_cast<unsigned>(i0) & mask, r1 = (static_cast<unsigned>(i0) + 1) & mask;
          y[k + m] = lerp2(r0, r1, fr, tf[m], lo[m], hi[m]);
        }
        vri = wrapD(vri + sum[3]);
      } else {
        for (int m = 0; m < 4; ++m) {
          y[k + m] = doInterpolation(vri, std::fabs(in4[m]), mask, tf[m], lo[m], hi[m]);
          vri = wrapD(vri + in4[m]);
        }
      }
    }
    // ProcessARateScalar for the remainder.
    for (; k < k1; ++k) {
      const float incr = inc[k - incBase];
      const float* lower; const float* higher; float tif;
      wave_->tablesFor(invRs * incr, lower, higher, tif);
      y[k] = doInterpolation(vri, std::fabs(incr), mask, tif, lower, higher);
      vri = wrapD(vri + incr);
    }
  }
  index_ = vri;
}

// --- StereoPanner (equal-power, spec formulas for mono and stereo input) ---------------
void StereoPannerNode::process(Context& c, Bus& out) {
  float pc;
  const float* pv = pan.process(c.currentFrame(), c.scratch(0), pc);
  if (in.silent) { out.clear(); return; }
  out.ch = 2;
  out.silent = false;
  const double h = kPi / 2;
  float* L = out.d[0];
  float* R = out.d[1];
  // The law follows the input's channel count in Chromium's sense (declIn), not the samples:
  // a mono signal next to a silent stereo connection is panned as stereo with L = R.
  const bool stereo = in.ch == 2 || declInSnap >= 2;
  if (stereo && in.ch == 1) std::memcpy(in.d[1], in.d[0], sizeof(float) * kQ);
  if (!stereo) {
    const float* x = in.d[0];
    if (!pv) {
      const double p = std::clamp<double>(pc, -1, 1), u = (p + 1) / 2;
      const float gl = static_cast<float>(std::cos(u * h)), gr = static_cast<float>(std::sin(u * h));
      for (int i = 0; i < kQ; ++i) { L[i] = x[i] * gl; R[i] = x[i] * gr; }
    } else {
      for (int i = 0; i < kQ; ++i) {
        const double p = std::clamp<double>(pv[i], -1, 1), u = (p + 1) / 2;
        L[i] = static_cast<float>(x[i] * std::cos(u * h));
        R[i] = static_cast<float>(x[i] * std::sin(u * h));
      }
    }
  } else {
    const float* xl = in.d[0];
    const float* xr = in.d[1];
    for (int i = 0; i < kQ; ++i) {
      const double p = std::clamp<double>(pv ? pv[i] : pc, -1, 1);
      const double u = p <= 0 ? p + 1 : p;
      const double gl = std::cos(u * h), gr = std::sin(u * h);
      if (p <= 0) { L[i] = static_cast<float>(xl[i] + xr[i] * gl); R[i] = static_cast<float>(xr[i] * gr); }
      else { L[i] = static_cast<float>(xl[i] * gl); R[i] = static_cast<float>(xr[i] + xl[i] * gr); }
    }
  }
  in.clear();
}

// --- AudioBufferSource ------------------------------------------------------------------
void BufferSourceNode::start(double when, double offset) {
  ScheduledSource::start(when);
  offset_ = std::max(0.0, offset);
  if (buffer) offset_ = std::min(offset_, buffer->duration());
  // ClampGrainParameters: at playbackRate 1 (and no detune) the offset snaps to a whole frame, so the
  // buffer plays without interpolation; otherwise the fractional position is kept.
  if (buffer && playbackRate.value() == 1.0f && detune.value() == 0.0f)
    offsetIndex_ = static_cast<double>(timeToSampleFrame(offset_, buffer->sampleRate, Rounding::Nearest));
  else
    offsetIndex_ = buffer ? offset_ * buffer->sampleRate : 0;
}

int64_t BufferSourceNode::sourceEnd() const {
  if (!buffer || loop) return stopFrame;
  const double rate = playbackRate.value() * std::exp2(detune.value() / 1200) * buffer->sampleRate / ctx->sampleRate();
  if (rate <= 0) return stopFrame;
  const double frames = (buffer->length - offset_ * buffer->sampleRate) / rate;
  const int64_t natural = startFrame + static_cast<int64_t>(std::ceil(std::max(0.0, frames))) + 1;
  return std::min(stopFrame, natural);
}

void BufferSourceNode::process(Context& c, Bus& out) {
  const int64_t f0 = c.currentFrame();
  float pr, dt;
  playbackRate.process(f0, c.scratch(0), pr);
  detune.process(f0, c.scratch(1), dt);
  if (!buffer || finished_ || f0 + kQ <= startFrame || f0 >= stopFrame) { out.clear(); return; }
  const int k0 = static_cast<int>(std::max<int64_t>(0, startFrame - f0));
  const int k1 = static_cast<int>(std::min<int64_t>(kQ, stopFrame - f0));
  const AudioBuffer& b = *buffer;
  out.zero(b.channels);
  // ComputePlaybackRate: (buffer rate / context rate) * playbackRate * 2^(detune/1200).
  double rate = b.sampleRate / c.sampleRate() * static_cast<double>(pr);
  rate *= std::pow(2.0, static_cast<double>(dt / 1200));
  if (!started_) {
    // Chromium's forward start-time adjustment: a start between two frames skips that fraction.
    started_ = true;
    index_ = offsetIndex_;
    const double startOffset = startTime * c.sampleRate() - static_cast<double>(startFrame);
    if (startOffset < 0 && rate != 0) index_ += std::fabs(startOffset * rate);
  }
  const double len = b.length;
  double idx = index_;
  for (int k = k0; k < k1; ++k) {
    if (loop) {
      if (idx >= len) idx = std::fmod(idx - len, len);
    } else if (idx >= len || idx < 0) {
      finished_ = true;
      break;
    }
    const unsigned i0 = static_cast<unsigned>(idx);
    const double fr = idx - i0;
    unsigned i1 = i0 + 1;
    if (loop && i1 >= len) i1 = 0;
    else if (i1 >= static_cast<unsigned>(b.length)) i1 = i0;
    for (int ch = 0; ch < b.channels; ++ch) {
      const float* d = b.data[ch].data();
      double v;
      if (i0 == i1 && i0 >= 1) v = d[i0] + (static_cast<double>(d[i0]) - d[i0 - 1]) * fr;  // extrapolate at the end
      else v = (1.0 - fr) * d[i0] + fr * d[i1];
      out.d[ch][k] = static_cast<float>(v);
    }
    idx += rate;
  }
  index_ = idx;
}

// --- WaveShaper -------------------------------------------------------------------------
void WaveShaperNode::process(Context&, Bus& out) {
  if (in.silent) { out.clear(); return; }
  out = in;
  in.clear();
  if (curve_.empty()) return;
  const std::vector<float>& cv = curve_;
  const int n = static_cast<int>(cv.size());
  const double half = (n - 1) / 2.0;
  for (int ch = 0; ch < out.ch; ++ch) {
    float* y = out.d[ch];
    for (int i = 0; i < kQ; ++i) {
      const double v = half * (static_cast<double>(y[i]) + 1);
      if (v < 0) y[i] = cv[0];
      else if (v >= n - 1) y[i] = cv[n - 1];
      else {
        const int k = static_cast<int>(v);
        const double f = v - k;
        y[i] = static_cast<float>((1 - f) * cv[k] + f * cv[k + 1]);
      }
    }
  }
}

// --- Delay ------------------------------------------------------------------------------
DelayNode::DelayNode(double sampleRate, double maxDelay) : Node(Kind::Delay), maxDelay_(maxDelay) {
  size_ = static_cast<size_t>(std::ceil(maxDelay * sampleRate)) + 2 * kQ + 4;
  for (auto& b : buf_) b.assign(size_, 0.0f);
}

void DelayNode::process(Context& c, Bus& out) {
  const int64_t f0 = c.currentFrame();
  float dc;
  const float* dv = delayTime.process(f0, c.scratch(0), dc);
  if (f0 - lastSound_ > static_cast<int64_t>(size_)) { out.clear(); return; }
  out.ch = 2;
  out.silent = false;
  const double sr = c.sampleRate();
  // Reading happens before this quantum is written (post-process), so delays shorter than
  // one quantum are clamped to 128 frames (the reference never uses them: tape 30 ms, echo 1.37 s).
  const double maxD = static_cast<double>(size_) - kQ - 2;
  for (int i = 0; i < kQ; ++i) {
    const double d = std::clamp((dv ? dv[i] : dc) * sr, static_cast<double>(kQ), maxD);
    double rp = static_cast<double>(write_ + i) - d;
    if (rp < 0) rp += static_cast<double>(size_);
    const size_t i0 = static_cast<size_t>(rp);
    const double f = rp - static_cast<double>(i0);
    const size_t i1 = (i0 + 1) % size_;
    for (int ch = 0; ch < 2; ++ch) out.d[ch][i] = static_cast<float>(buf_[ch][i0] + f * (buf_[ch][i1] - buf_[ch][i0]));
  }
}

void DelayNode::postProcess(Context& c) {
  in.accumulate(late_);  // feedback from the previous quantum (see Node::Edge::late)
  late_ = inLate;
  inLate.clear();
  const bool sound = !in.silent;
  if (sound) { in.toStereo(); lastSound_ = c.currentFrame(); }
  for (int i = 0; i < kQ; ++i) {
    const size_t w = (write_ + i) % size_;
    buf_[0][w] = sound ? in.d[0][i] : 0.0f;
    buf_[1][w] = sound ? in.d[1][i] : 0.0f;
  }
  write_ = (write_ + kQ) % size_;
  in.clear();
}

// --- Convolver (Chromium reverb.cc normalisation) ---------------------------------------
float ConvolverKernel::normalizationScale(const AudioBuffer& ir) {
  constexpr float kGainCalibration = -58;
  constexpr float kGainCalibrationSampleRate = 44100;
  constexpr float kMinPower = 0.000125f;
  float power = 0;
  for (int c = 0; c < ir.channels; ++c) {
    float p = 0;
    for (float v : ir.data[c]) p += v * v;
    power += p;
  }
  power = std::sqrt(power / (ir.channels * static_cast<float>(ir.length)));
  if (!std::isfinite(power) || power < kMinPower) power = kMinPower;
  float scale = 1 / power;
  scale *= std::pow(10.0f, kGainCalibration * 0.05f);
  if (ir.sampleRate) scale *= kGainCalibrationSampleRate / static_cast<float>(ir.sampleRate);
  if (ir.channels == 4) scale *= 0.5f;
  return scale;
}

std::unique_ptr<ConvolverKernel> ConvolverKernel::fromBuffer(const AudioBuffer& ir, bool normalize) {
  auto k = std::make_unique<ConvolverKernel>();
  const float scale = normalize ? normalizationScale(ir) : 1.0f;
  for (int c = 0; c < 2; ++c) {
    const auto& d = ir.data[std::min(c, ir.channels - 1)];
    k->ch[c] = std::make_unique<PartitionedConvolver>(d.data(), d.size(), scale);
  }
  k->length = static_cast<size_t>(ir.length);
  return k;
}

std::unique_ptr<ConvolverKernel> ConvolverNode::swapKernel(std::unique_ptr<ConvolverKernel> k) {
  std::swap(kernel_, k);
  return k;
}

void ConvolverNode::process(Context& c, Bus& out) {
  const int64_t f0 = c.currentFrame();
  if (!kernel_) { out.clear(); in.clear(); return; }
  if (in.silent && f0 - lastSound_ > static_cast<int64_t>(kernel_->length) + 40000) { out.clear(); return; }
  if (!in.silent) { lastSound_ = f0; in.toStereo(); }
  else in.zero(2);
  out.ch = 2;
  out.silent = false;
  kernel_->ch[0]->process(in.d[0], out.d[0]);
  kernel_->ch[1]->process(in.d[1], out.d[1]);
  in.clear();
}

// --- DynamicsCompressor -----------------------------------------------------------------
void CompressorNode::process(Context& c, Bus& out) {
  const int64_t f0 = c.currentFrame();
  float th, kn, ra, at, re;
  threshold.process(f0, c.scratch(0), th);
  knee.process(f0, c.scratch(0), kn);
  ratio.process(f0, c.scratch(0), ra);
  attack.process(f0, c.scratch(0), at);
  release.process(f0, c.scratch(0), re);
  if (in.silent) in.zero(1);
  const float* src[2] = {in.d[0], in.ch > 1 ? in.d[1] : in.d[0]};
  out.ch = 2;
  out.silent = false;
  float* dst[2] = {out.d[0], out.d[1]};
  kernel_.process(src, in.ch, dst, kQ, th, kn, ra, at, re);
  in.clear();
}

}  // namespace alt::wa
