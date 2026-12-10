// The sea, the strange loop, the moss garden, the patient circle and the thinking ocean:
// voices (L420-L586) and their blocks of tick() (L825-L861).
#include <algorithm>
#include <cmath>

#include "core/js_math.h"
#include "world/world.h"

namespace alt {

using namespace ref;
using wa::BiquadType;
using wa::OscType;

namespace {
constexpr double kPi = 3.141592653589793;
constexpr BiquadType LP = BiquadType::Lowpass, BP = BiquadType::Bandpass, HP = BiquadType::Highpass;
int mod(int a, int n) { return ((a % n) + n) % n; }
int floorDiv(int a, int n) { return static_cast<int>(std::floor(static_cast<double>(a) / n)); }
}  // namespace

// ---------------------------------------------------------------------------------------
// the sea (L420-L463)
void World::playSea(int i, double t) {
  const Orb& v = V_[i];
  traceCall("playSea", {v.note, v.pan, t});
  wa::Context::VoiceScope voice(c_);
  const double fr = mtof(v.note), x = P(kAxis), det = (dice() * 2 - 1) * P(kWind) * 6;
  auto& pan = panner(v.pan);
  // deep rounded tone, blooming slowly, as if heard through water
  const double am = 1 - x * .35;
  auto& lp = f(LP, fr * 2.4, .3);
  auto& e = g(0);
  lp.frequency.setValueAtTime(static_cast<float>(fr * 2.4), t);
  lp.frequency.setTargetAtTime(static_cast<float>(fr * 1.15), t + .3, 2);
  e.gain.setValueAtTime(0, t);
  e.gain.linearRampToValueAtTime(static_cast<float>(.16 * am), t + .4);
  e.gain.setTargetAtTime(0, t + .6, 2.8);
  struct Pt { double m; OscType ty; double gv, dd; };
  for (const Pt& p : {Pt{1, OscType::Sine, 1, 0}, Pt{.5, OscType::Sine, .5, 0}, Pt{2, OscType::Triangle, .1, 0}, Pt{1, OscType::Triangle, .22, 7}}) {
    auto& o = osc(p.ty, 440);
    o.frequency.setValueAtTime(static_cast<float>(fr * p.m * 1.006), t);
    o.frequency.exponentialRampToValueAtTime(static_cast<float>(fr * p.m), t + .7);
    o.detune.setValue(static_cast<float>(det + p.dd));
    auto& og = g(p.gv);
    o.connect(og).connect(lp);
    o.start(t);
    o.stop(t + 14);
  }
  lp.connect(e).connect(pan);
  softVoice(fr, t, .03 * (1 - x * .3), det, pan, v.pan, true);
  if (x > .05) {
    // low sonar pulse in open water
    auto& po = osc(OscType::Triangle, 440);
    auto& pl = f(LP, fr * .9, .5);
    auto& pe = g(0);
    po.frequency.setValueAtTime(static_cast<float>(fr * .505), t);
    po.frequency.exponentialRampToValueAtTime(static_cast<float>(fr * .5), t + .5);
    pe.gain.setValueAtTime(0, t);
    pe.gain.linearRampToValueAtTime(static_cast<float>(.08 * x), t + .07);
    pe.gain.exponentialRampToValueAtTime(.0001f, t + 7.5);
    po.connect(pl).connect(pe).connect(pan);
    po.start(t);
    po.stop(t + 7.6);
    // far song: a slow rising glide, low and veiled
    if (dice() < .45 * x) {
      auto& so = osc(OscType::Triangle, 440);
      auto& sl = f(LP, 520, 1);
      auto& se = g(0);
      auto& vb = osc(OscType::Sine, 440);
      auto& vbg = g(12);
      const double b = fr / 2;
      so.frequency.setValueAtTime(static_cast<float>(b * .94), t + .4);
      so.frequency.exponentialRampToValueAtTime(static_cast<float>(b), t + 1.8);
      so.frequency.setValueAtTime(static_cast<float>(b), t + 3.4);
      so.frequency.exponentialRampToValueAtTime(static_cast<float>(b * 1.0595), t + 5);
      vb.frequency.setValue(3.8f);
      vb.connect(vbg).connect(so.detune);
      se.gain.setValueAtTime(0, t + .4);
      se.gain.linearRampToValueAtTime(static_cast<float>(.07 * x), t + 2.4);
      se.gain.setTargetAtTime(0, t + 5, 1.6);
      so.connect(sl).connect(se).connect(pan);
      so.start(t + .4);
      vb.start(t + .4);
      so.stop(t + 11);
      vb.stop(t + 11);
    }
  }
}

void World::seaWave(double t, double D, double size) {
  traceCall("seaWave", {t, D, size});
  wa::Context::VoiceScope voice(c_);
  const double x = S_.e[kMare].p[kAxis], crash = 1 - x * .8, peak = .05 + .12 * size;
  auto& s = noiseSrc();
  s.playbackRate.setValue(static_cast<float>(.7 + dice() * .4));
  auto& lp = f(LP, 180, .6);
  auto& e = g(0);
  auto& p = c_.panner(0);
  p.pan.setValue(static_cast<float>((dice() * 2 - 1) * .5));
  lp.frequency.setValueAtTime(140, t);
  lp.frequency.exponentialRampToValueAtTime(static_cast<float>(260 + 650 * size * crash), t + D * .85);
  lp.frequency.exponentialRampToValueAtTime(static_cast<float>(320 + 1300 * crash * size), t + D * .88);
  lp.frequency.exponentialRampToValueAtTime(180, t + D + 3.5);
  e.gain.setValueAtTime(0, t);
  e.gain.linearRampToValueAtTime(static_cast<float>(peak * .5), t + D * .8);
  e.gain.linearRampToValueAtTime(static_cast<float>(peak * (.65 + .55 * crash)), t + D * .88);
  e.gain.setTargetAtTime(0, t + D * .9, 1.2);
  s.connect(lp).connect(e).connect(p).connect(*A_.envM);
  s.start(t, dice() * 2);
  s.stop(t + D + 6);
  if (crash > .25 && size > .15) {
    auto& s2 = noiseSrc();
    auto& hp = f(BP, 900, .7);
    auto& e2 = g(0);
    const double t0 = t + D * .86;
    hp.frequency.setValueAtTime(1100, t0);
    hp.frequency.exponentialRampToValueAtTime(2200, t0 + 3.5);
    e2.gain.setValueAtTime(0, t0);
    e2.gain.linearRampToValueAtTime(static_cast<float>(.03 * size * crash), t0 + .3);
    e2.gain.setTargetAtTime(0, t0 + .5, 1.1);
    s2.connect(hp).connect(e2).connect(p);
    s2.start(t0, dice() * 2);
    s2.stop(t0 + 6);
  }
}

void World::lap(double t) {
  traceCall("lap", {t});
  wa::Context::VoiceScope voice(c_);
  const int n = 2 + static_cast<int>(std::floor(dice() * 4));
  const double pan = (dice() * 2 - 1) * .6;
  for (int i = 0; i < n; ++i) {
    const double tt = t + i * (.05 + dice() * .14);
    auto& s = noiseSrc();
    const double f0 = 140 + dice() * 320;
    auto& bp = f(BP, f0, 5 + dice() * 6);
    auto& e = g(0);
    auto& p = c_.panner(0);
    p.pan.setValue(static_cast<float>(pan + (dice() - .5) * .2));
    bp.frequency.setValueAtTime(static_cast<float>(f0), tt);
    bp.frequency.exponentialRampToValueAtTime(static_cast<float>(f0 * (dice() < .5 ? .6 : 1.5)), tt + .14);
    e.gain.setValueAtTime(0, tt);
    e.gain.linearRampToValueAtTime(static_cast<float>(.14 + dice() * .12), tt + .02);
    e.gain.exponentialRampToValueAtTime(.0001f, tt + .14 + dice() * .14);
    s.connect(bp).connect(e).connect(p).connect(*A_.lapBus);
    s.start(tt, dice() * 3);
    s.stop(tt + .25);
  }
  if (dice() < .18) {
    auto& o = osc(OscType::Sine, 440);
    auto& e = g(0);
    const double tt = t + dice() * .3, f0 = 260 + dice() * 320;
    o.frequency.setValueAtTime(static_cast<float>(f0), tt);
    o.frequency.exponentialRampToValueAtTime(static_cast<float>(f0 * 1.7), tt + .04);
    e.gain.setValueAtTime(0, tt);
    e.gain.linearRampToValueAtTime(.025f, tt + .004);
    e.gain.exponentialRampToValueAtTime(.0001f, tt + .06);
    o.connect(e).connect(*A_.lapBus);
    o.start(tt);
    o.stop(tt + .08);
  }
}

// ---------------------------------------------------------------------------------------
// the strange loop (L466-L485, L833-L839)
void World::escRetune() {
  if (!built_) return;
  const double n = c_.currentTime();
  const int Tm = 57 + esc_.pcs[0];
  for (auto& d : A_.dO) d.o->frequency.setTargetAtTime(static_cast<float>(mtof(Tm - 12 + d.m)), n, 4);
}

void World::modeStep(int dir) {
  if (dir < 0) { esc_.pcs[kLower[mod(esc_.mi, 7)]] -= 1; esc_.mi++; }
  else { esc_.mi--; esc_.pcs[kLower[mod(esc_.mi, 7)]] += 1; }
  if (esc_.pcs[0] < -9) for (int& x : esc_.pcs) x += 12;
  if (esc_.pcs[0] > 9) for (int& x : esc_.pcs) x -= 12;
  if (built_ && S_.env == kEscher) escRetune();
}

void World::buildEsc(Rng& r) {
  const int T = static_cast<int>(std::floor(r() * 12)) - 5;
  static constexpr int base[7] = {0, 2, 4, 6, 7, 9, 11};
  for (int i = 0; i < 7; ++i) esc_.pcs[i] = base[i] + T;
  esc_.mi = 0;
  const int n = static_cast<int>(std::floor(r() * 7));
  for (int i = 0; i < n; ++i) modeStep(-1);
  int d = 2 + static_cast<int>(std::floor(r() * 3));
  static constexpr int steps[6] = {-2, -1, 0, 1, 1, 2};
  for (int i = 0; i < 8; ++i) {
    if (i && r() < .22) { esc_.motif[i] = -1; continue; }
    d = std::max(0, std::min(9, d + steps[static_cast<int>(std::floor(r() * 6))]));
    esc_.motif[i] = d;
  }
  esc_.step = 0; esc_.next = 0; esc_.cyc = 0; esc_.sd = 0; esc_.shepNext = 0; esc_.shT = 0;
}

int World::escMidi(int d) const { return 57 + esc_.pcs[d % 7] + 12 * floorDiv(d, 7); }

void World::metaStep(double meta, int dir) {
  int* m = esc_.motif;
  if (dice() < meta * .8) {
    const int i = static_cast<int>(std::floor(dice() * 8)), nb = m[(i + 7) % 8];
    if (m[i] < 0) {
      m[i] = std::max(0, (nb >= 0 ? nb : 3) + (dice() < .5 ? 1 : -1));
    } else {
      int live = 0;
      for (int k = 0; k < 8; ++k) live += m[k] >= 0;
      if (dice() < .15 && live > 4) {
        m[i] = -1;
      } else {
        static constexpr int steps[4] = {-2, -1, 1, 2};
        m[i] = std::max(0, std::min(9, m[i] + steps[static_cast<int>(std::floor(dice() * 4))]));
      }
    }
  }
  if (dir && dice() < meta * .35) modeStep(dir);
}

void World::escNote(double midi, double t, double lvl, double w, bool fig) {
  traceCall("escNote", {midi, t, lvl, w, fig ? 1.0 : 0.0});
  wa::Context::VoiceScope voice(c_);
  const double fr = mtof(midi);
  auto& pan = panner(fig ? -.25 : .3);
  auto& lp = f(LP, fr * (2 + 4 * w), .5);
  auto& e = g(0);
  e.gain.setValueAtTime(0, t);
  if (fig) { e.gain.linearRampToValueAtTime(static_cast<float>(.12 * lvl), t + .02); e.gain.setTargetAtTime(0, t + .03, 1.4); }
  else { e.gain.linearRampToValueAtTime(static_cast<float>(.1 * lvl), t + .18); e.gain.setTargetAtTime(0, t + .25, 1.8); }
  struct Pt { double m; OscType ty; double gv; };
  const Pt figParts[3] = {{1, OscType::Sine, 1}, {2, OscType::Triangle, .16}, {3.003, OscType::Sine, .05}};
  const Pt canParts[3] = {{1, OscType::Sine, 1}, {2, OscType::Sine, .22}, {4, OscType::Sine, .05}};
  for (const Pt& p : fig ? figParts : canParts) {
    auto& o = osc(p.ty, fr * p.m);
    auto& og = g(p.gv);
    o.connect(og).connect(lp);
    o.start(t);
    o.stop(t + 9);
  }
  lp.connect(e).connect(pan);
}

void World::shepNote(int sd) {
  traceCall("shepNote", {static_cast<double>(sd)});
  wa::Context::VoiceScope voice(c_);
  const EnvState& p = S_.e[kEscher];
  const int pc = mod(57 + esc_.pcs[mod(sd, 7)], 12);
  const double t = c_.currentTime() + .05, dur = 3.5 + p.p[kSlow] * 5;
  auto& e = g(0);
  const double fLow = mtof(12 + pc);
  e.gain.setValueAtTime(0, t);
  e.gain.linearRampToValueAtTime(static_cast<float>(.09 * p.p[kVert]), t + 1.6);
  e.gain.setValueAtTime(static_cast<float>(.09 * p.p[kVert]), t + dur);
  e.gain.setTargetAtTime(0, t + dur, 1.2);
  e.connect(*A_.envE);
  for (int k = 1; k < 10; ++k) {
    const double fq = fLow * std::pow(2, k);
    if (fq > 6000) break;
    const double x = std::log2(fq / 330), wg = std::exp(-x * x / 2);
    if (wg < .02) continue;
    auto& o = osc(OscType::Sine, fq);
    auto& og = g(wg);
    o.connect(og).connect(e);
    o.start(t);
    o.stop(t + dur + 6);
  }
}

void World::tickEscher(double now, double dt) {
  const EnvState& p = S_.e[kEscher];
  const double cn = clk();
  const int dir = p.p[kAxis] < .42 ? -1 : p.p[kAxis] > .58 ? 1 : 0, L = 8;
  esc_.w = .5 + .5 * std::sin(2 * kPi * now / 240) * p.p[kAmb];
  if (esc_.next < cn - .5) esc_.next = cn + .1;
  while (esc_.next < cn + .25) {
    const int k = esc_.step, d = esc_.motif[k], cd = esc_.motif[L - 1 - k];
    const double sd = .85 / speed();
    if (d >= 0) {
      emitAt(esc_.next, ALT_EV_STEP, esc_.cyc * L + k, 0, escMidi(d));
      if (running_ && built_) escNote(escMidi(d), esc_.next, .45 + .55 * esc_.w, esc_.w, true);
    }
    if (p.p[kCanon] > .05 && cd >= 0 && dice() < .4 + .6 * p.p[kCanon]) {
      emitAt(esc_.next + sd * .5, ALT_EV_STEP, esc_.cyc * L + k, 1, escMidi(cd) - 12);
      if (running_ && built_) escNote(escMidi(cd) - 12, esc_.next + sd * .5, (.45 + .55 * (1 - esc_.w)) * p.p[kCanon], 1 - esc_.w, false);
    }
    esc_.step = (k + 1) % L;
    if (esc_.step == 0) { esc_.cyc++; metaStep(p.p[kMeta], dir); }
    esc_.next += sd;
  }
  if (now > esc_.shepNext) {
    esc_.shepNext = now + 3.5 + p.p[kSlow] * 5;
    if (dir) esc_.sd += dir;
    esc_.shT = now;
    if (running_ && built_ && p.p[kVert] > .02) shepNote(esc_.sd);
  }
  stAcc_ += dt;
  if (stAcc_ > 1) stAcc_ = 0;
}

// ---------------------------------------------------------------------------------------
// the moss garden (L488-L515, L840-L846)
void World::gardenPad(int i, double t) {
  const Orb& v = V_[i];
  traceCall("gardenPad", {v.note, v.pan, t});
  wa::Context::VoiceScope voice(c_);
  const EnvState& p = S_.e[kGiardino];
  const double fr = mtof(v.note - 12);
  auto& pan = panner(v.pan * .8);
  auto& lp = f(LP, fr * 3, .4);
  auto& e = g(0);
  const double L = .065;
  lp.frequency.setValueAtTime(static_cast<float>(fr * 1.5), t);
  lp.frequency.linearRampToValueAtTime(static_cast<float>(fr * 3.5), t + 4);
  lp.frequency.setTargetAtTime(static_cast<float>(fr * 2), t + 6, 3);
  e.gain.setValueAtTime(0, t);
  e.gain.linearRampToValueAtTime(static_cast<float>(L), t + 3.5);
  e.gain.setValueAtTime(static_cast<float>(L), t + 7);
  e.gain.setTargetAtTime(0, t + 7, 3);
  struct Pt { OscType ty; double d; };
  for (const Pt& q : {Pt{OscType::Triangle, -7}, Pt{OscType::Triangle, 7}, Pt{OscType::Sine, 0}, Pt{OscType::Sawtooth, 3}}) {
    auto& o = osc(q.ty, fr);
    o.detune.setValue(static_cast<float>(q.d + (dice() - .5) * p.p[kWind] * 8));
    auto& og = g(q.ty == OscType::Sawtooth ? .12 : .5);
    o.connect(og).connect(lp);
    o.start(t);
    o.stop(t + 20);
  }
  lp.connect(e).connect(pan);
}

void World::kotoNote(double midi, double t, double bend, wa::StereoPannerNode& pan, double panV) {
  traceCall("kotoNote", {midi, t, bend, panV});
  const double fr = mtof(midi);
  auto& out = g(1);
  out.connect(pan);
  for (int n = 1; n <= 6; ++n) {
    auto& o = osc(OscType::Sine, 440);
    auto& e = g(0);
    const double fq = fr * n * (1 + .0006 * n * n);
    o.frequency.setValueAtTime(static_cast<float>(fq), t);
    if (bend != 0) {
      const double tb = t + .35 + dice() * .25;
      o.frequency.setValueAtTime(static_cast<float>(fq), tb);
      o.frequency.setTargetAtTime(static_cast<float>(fq * std::pow(2, bend / 12)), tb, .09);
    }
    e.gain.setValueAtTime(0, t);
    e.gain.linearRampToValueAtTime(static_cast<float>(.085 / std::pow(n, 1.15)), t + .002);
    e.gain.setTargetAtTime(0, t + .003, 1.6 / std::pow(n, .7));
    o.connect(e).connect(out);
    o.start(t);
    o.stop(t + 7);
  }
  auto& s = noiseSrc();
  auto& bp = f(BP, 2600, 2);
  auto& ne = g(0);
  ne.gain.setValueAtTime(.04f, t);
  ne.gain.exponentialRampToValueAtTime(.0001f, t + .03);
  s.connect(bp).connect(ne).connect(out);
  s.start(t, dice() * 3);
  s.stop(t + .05);
}

void World::kotoPhrase(double t) {
  wa::Context::VoiceScope voice(c_);
  const double r1 = dice(), r2 = dice();
  const int n = 1 + static_cast<int>(std::floor(r1 * r2 * 3.2));
  const double panV = (dice() - .5) * .6;
  auto& pan = panner(panV);
  int d = static_cast<int>(std::floor(dice() * 5));
  double tt = t;
  static constexpr int steps[5] = {-2, -1, 1, 1, 2};
  for (int i = 0; i < n; ++i) {
    const int deg = mod(d, 5), oc = floorDiv(d, 5) * 12, midi = modeRoot() + 12 + kInIv[deg] + oc;
    int bend = 0;
    if (i == n - 1 && dice() < .4) {
      bend = (kInIv[(deg + 1) % 5] - kInIv[deg] + 12) % 12;
      if (!bend || bend > 3) bend = 2;
    }
    kotoNote(midi, tt, bend, pan, panV);
    d += steps[static_cast<int>(std::floor(dice() * 5))];
    tt += .9 + dice() * 1.4;
  }
}

void World::shishi(double t, double pitch) {
  traceCall("shishi", {t, pitch});
  wa::Context::VoiceScope voice(c_);
  auto& out = g(1);
  out.connect(*A_.envG);
  out.connect(g(.6)).connect(*A_.revIn);
  for (auto [d, l] : {std::pair<double, double>{0, 1}, {.17, .4}}) {
    const double tt = t + d;
    auto& o = osc(OscType::Sine, 440);
    auto& e = g(0);
    o.frequency.setValueAtTime(static_cast<float>(pitch * 1.25), tt);
    o.frequency.exponentialRampToValueAtTime(static_cast<float>(pitch), tt + .03);
    e.gain.setValueAtTime(0, tt);
    e.gain.linearRampToValueAtTime(static_cast<float>(.13 * l), tt + .002);
    e.gain.setTargetAtTime(0, tt + .003, .045);
    o.connect(e).connect(out);
    o.start(tt);
    o.stop(tt + .4);
    auto& s = noiseSrc();
    auto& bp = f(BP, 1700, 3);
    auto& ne = g(0);
    ne.gain.setValueAtTime(static_cast<float>(.06 * l), tt);
    ne.gain.exponentialRampToValueAtTime(.0001f, tt + .04);
    s.connect(bp).connect(ne).connect(out);
    s.start(tt, dice() * 3);
    s.stop(tt + .06);
  }
  auto& s = noiseSrc();
  auto& bp = f(BP, 1100, 1.5);
  auto& e = g(0);
  const double t2 = t + .05;
  e.gain.setValueAtTime(0, t2);
  e.gain.linearRampToValueAtTime(.025f, t2 + .1);
  e.gain.setTargetAtTime(0, t2 + .3, .35);
  s.connect(bp).connect(e).connect(out);
  s.start(t2, dice() * 3);
  s.stop(t2 + 2);
}

void World::drip(double t) {
  traceCall("drip", {t});
  wa::Context::VoiceScope voice(c_);
  const int iv = kInIv[static_cast<int>(std::floor(dice() * 5))];
  const double fr = mtof(modeRoot() + 24 + iv + (dice() < .3 ? -12 : 0));
  auto& out = g(1);
  auto& pan = c_.panner(0);
  pan.pan.setValue(static_cast<float>(.45 + (dice() - .5) * .3));
  out.connect(pan);
  pan.connect(*A_.envG);
  out.connect(g(1.2)).connect(*A_.revIn);
  auto& ch = osc(OscType::Sine, 440);
  auto& ce = g(0);
  ch.frequency.setValueAtTime(static_cast<float>(fr * .6), t);
  ch.frequency.exponentialRampToValueAtTime(static_cast<float>(fr * 1.05), t + .018);
  ce.gain.setValueAtTime(.05f, t);
  ce.gain.exponentialRampToValueAtTime(.0001f, t + .03);
  ch.connect(ce).connect(out);
  ch.start(t);
  ch.stop(t + .05);
  struct Pt { double m, l, tc; };
  for (const Pt& q : {Pt{1, .05, .9}, Pt{2, .012, .35}}) {
    auto& o = osc(OscType::Sine, fr * q.m);
    auto& e = g(0);
    e.gain.setValueAtTime(0, t + .012);
    e.gain.linearRampToValueAtTime(static_cast<float>(q.l), t + .02);
    e.gain.setTargetAtTime(0, t + .025, q.tc);
    o.connect(e).connect(out);
    o.start(t);
    o.stop(t + 4);
  }
}

void World::rake(double t) {
  traceCall("rake", {t});
  wa::Context::VoiceScope voice(c_);
  auto& s = noiseSrc();
  auto& bp = f(BP, 2600, .8);
  auto& e = g(0);
  auto& p = c_.panner(0);
  const int n = 3 + static_cast<int>(std::floor(dice() * 3));
  p.pan.setValue(static_cast<float>((dice() - .5) * .8));
  e.gain.setValueAtTime(0, t);
  for (int i = 0; i < n; ++i) {
    const double a = t + i * .55;
    e.gain.linearRampToValueAtTime(.02f, a + .15);
    e.gain.linearRampToValueAtTime(.002f, a + .45);
  }
  e.gain.linearRampToValueAtTime(0, t + n * .55 + .1);
  s.connect(bp).connect(e).connect(p).connect(*A_.envG);
  s.start(t, dice() * 2);
  s.stop(t + n * .55 + .3);
}

void World::rustle(double t) {
  traceCall("rustle", {t});
  wa::Context::VoiceScope voice(c_);
  auto& s = noiseSrc();
  auto& hp = f(HP, 2800);
  auto& e = g(0);
  e.gain.setValueAtTime(0, t);
  for (int i = 0; i < 7; ++i) {
    const double a = t + i * .09 + dice() * .05;
    e.gain.linearRampToValueAtTime(static_cast<float>(.012 + dice() * .01), a + .02);
    e.gain.linearRampToValueAtTime(.001f, a + .07);
  }
  e.gain.linearRampToValueAtTime(0, t + .85);
  s.connect(hp).connect(e).connect(*A_.envG);
  s.start(t, dice() * 3);
  s.stop(t + 1);
}

void World::tickGarden(double now, double dt) {
  const EnvState& p = S_.e[kGiardino];
  const double quiet = 1 - p.p[kMa] * .6;
  if (running_) mossT_ += dt;
  for (int i = 0; i < 2; ++i) {
    Bam& b = bam_[i];
    b.ph += dt * (.4 + p.p[kWater] * 1.2) / b.base;
    if (b.ph >= 1) {
      b.ph -= 1;
      emit(ALT_EV_BAM, kGiardino, i);
      if (running_ && built_ && dice() > p.p[kMa] * .3) shishi(c_.currentTime() + .05, b.pitch);
    }
  }
  if (dice() < dt * p.p[kWater] * .2 * (.25 + .75 * p.p[kAxis]) * quiet) {
    const double a = dice() * 6.28, r = dice();
    emitAt(c_.currentTime(), ALT_EV_DRIP, 0, 0, a, r);
    if (running_ && built_) drip(c_.currentTime() + .05);
  }
  if (running_ && built_) {
    if (dice() < dt * p.p[kKoto] / 25 * (1 - p.p[kMa] * .5)) kotoPhrase(c_.currentTime() + .1);
    if (dice() < dt * (1 - p.p[kAxis]) / 150 * quiet) rake(c_.currentTime() + .1);
  }
  if (leafCount_ < 8 && dice() < dt * (.25 + p.p[kWind]) / 40) {
    const double x0 = .08 + dice() * .7, y0 = .1 + dice() * .75, rot = dice() * 6, sz = .8 + dice() * .5, col = dice();
    leafT0_[leafCount_++] = now;
    emitAt(c_.currentTime(), ALT_EV_LEAF, 0, 0, x0, y0, rot, sz, col);
    if (running_ && built_) rustle(c_.currentTime() + .05);
  }
  int w = 0;
  for (int i = 0; i < leafCount_; ++i) if (now - leafT0_[i] < 110) leafT0_[w++] = leafT0_[i];
  leafCount_ = w;
}

// ---------------------------------------------------------------------------------------
// the patient circle (L518-L539, L847-L852)

// Array.prototype.sort of V8 (Torque TimSort) for arrays shorter than 64, which is what a
// random comparator (L519: sort(()=>r()-.5)) depends on: one run detection, then binary
// insertion sort. Returns the permuted indices.
namespace {
template <class Cmp>
void v8SortSmall(int* a, int n, Cmp cmp) {
  if (n < 2) return;
  // CountAndMakeRun(0, n)
  int run = 2;
  {
    const int order = cmp(a[1], a[0]);
    const bool desc = order < 0;
    int prev = a[1];
    for (int i = 2; i < n; ++i) {
      const int o = cmp(a[i], prev);
      if (desc ? o >= 0 : o < 0) break;
      prev = a[i];
      ++run;
    }
    if (desc) std::reverse(a, a + run);
  }
  if (run < n) {
    // BinaryInsertionSort(0, run, n)
    for (int start = run; start < n; ++start) {
      int left = 0, right = start;
      const int pivot = a[start];
      while (left < right) {
        const int mid = left + ((right - left) >> 1);
        if (cmp(pivot, a[mid]) < 0) right = mid;
        else left = mid + 1;
      }
      for (int q = start; q > left; --q) a[q] = a[q - 1];
      a[left] = pivot;
    }
  }
}
}  // namespace

void World::buildRings(Rng& r) {
  Ring old[6];
  const int oldCount = ringCount_;
  std::copy(rings_, rings_ + 6, old);
  ringCount_ = 6;
  for (int i = 0; i < 6; ++i) {
    const Tier& T = kTiers[i];
    Ring R{};
    R.M = T.m[static_cast<int>(std::floor(r() * T.mCount))];
    int hs[4];
    std::copy(T.h, T.h + T.hCount, hs);
    // the comparator's sign: r()-.5 < 0 means "a before b"; > 0 and == 0 per V8
    v8SortSmall(hs, T.hCount, [&r](int, int) { const double v = r() - .5; return v < 0 ? -1 : v > 0 ? 1 : 0; });
    R.hn = std::min(T.hCount, 2 + static_cast<int>(std::floor(r() * 2)));
    std::copy(hs, hs + R.hn, R.hs);
    R.d = .25 + r() * .35;
    R.rot = static_cast<int>(std::floor(r() * R.M));
    R.ang0 = r() * 2 * kPi / R.M;
    R.stepBase = (1.45 - i * .12) * (.85 + r() * .3);
    R.pan = i ? ((i % 2 ? 1 : -1) * (.15 + i * .1)) : 0;
    R.step = 0;
    R.next = 0;
    R.muted = i < oldCount ? old[i].muted : false;
    rings_[i] = R;
  }
}

int World::kOf(int i) const {
  const Ring& r = rings_[i];
  return std::max(1, std::min(r.M - 1, static_cast<int>(jsRound(r.M * r.d * (.3 + S_.e[kMandala].p[kDens] * 1.4)))));
}

bool World::isHit(int i, int s) const {
  const int k = kOf(i);
  return ((s + rings_[i].rot) * k) % rings_[i].M < k;
}

double World::harmFreq(int h) const {
  const double fq = mtof(modeRoot() - 12) * h, m = 69 + 12 * std::log2(fq / 440);
  const double c = (jsRound(m) - m) * 100 * (1 - S_.e[kMandala].p[kPure]);
  return fq * std::pow(2, c / 1200);
}

void World::mallet(double fr, double t, double lvl, double panV) {
  traceCall("mallet", {fr, t, lvl, panV});
  wa::Context::VoiceScope voice(c_);
  auto& out = panner(panV);
  const double x = S_.e[kMandala].p[kAxis];
  if (x < .97) {
    const double w = 1 - x;
    auto& e = g(0);
    auto& e2 = g(0);
    auto& o = osc(OscType::Sine, fr);
    auto& o2 = osc(OscType::Sine, fr * 3.93);
    e.gain.setValueAtTime(0, t);
    e.gain.linearRampToValueAtTime(static_cast<float>(.11 * lvl * w), t + .004);
    e.gain.setTargetAtTime(0, t + .005, .34);
    e2.gain.setValueAtTime(0, t);
    e2.gain.linearRampToValueAtTime(static_cast<float>(.03 * lvl * w), t + .003);
    e2.gain.setTargetAtTime(0, t + .004, .06);
    o.connect(e).connect(out);
    o2.connect(e2).connect(out);
    o.start(t); o2.start(t);
    o.stop(t + 2.4); o2.stop(t + .6);
  }
  if (x > .03) {
    auto& e = g(0);
    auto& tr = g(.75);
    auto& lf = osc(OscType::Sine, 4.8);
    auto& lg = g(.25);
    auto& o = osc(OscType::Sine, fr);
    auto& o2 = osc(OscType::Sine, fr * 4.01);
    auto& g2 = g(.12);
    lf.connect(lg).connect(tr.gain);
    e.gain.setValueAtTime(0, t);
    e.gain.linearRampToValueAtTime(static_cast<float>(.07 * lvl * x), t + .006);
    e.gain.setTargetAtTime(0, t + .01, 1.5);
    o.connect(e);
    o2.connect(g2).connect(e);
    e.connect(tr).connect(out);
    for (wa::OscillatorNode* n : {&o, &o2, &lf}) { n->start(t); n->stop(t + 7); }
  }
}

void World::whoosh() {
  traceCall("whoosh", {});
  wa::Context::VoiceScope voice(c_);
  const double t = c_.currentTime() + .05;
  auto& s = noiseSrc();
  auto& bp = f(BP, 300, 1.2);
  auto& e = g(0);
  bp.frequency.setValueAtTime(250, t);
  bp.frequency.exponentialRampToValueAtTime(2600, t + 2.2);
  bp.frequency.exponentialRampToValueAtTime(220, t + 5);
  e.gain.setValueAtTime(0, t);
  e.gain.linearRampToValueAtTime(.07f, t + 1.8);
  e.gain.setTargetAtTime(0, t + 2.6, 1);
  s.connect(bp).connect(e).connect(*A_.fog);
  s.start(t);
  s.stop(t + 7);
}

void World::tickMandala(double now, double dt) {
  // The blow's reset lives in drawMandala in the reference (L1131); here it runs in the tick.
  if (blowStart_ != 0 && now - blowStart_ >= 5) {
    growT_ = 0;
    blowStart_ = 0;
    emit(ALT_EV_BLOW_DONE, kMandala);
  }
  const EnvState& p = S_.e[kMandala];
  const int allowed = 1 + static_cast<int>(jsRound(p.p[kRings] * 5));
  const double cn = clk();
  if (running_) growT_ += dt;
  const double gs = (S_.session ? S_.session * 60 * .3 : 420) / 5;
  mRevealed_ = growT_ > 0 ? std::min(allowed, 1 + static_cast<int>(std::floor(growT_ / gs))) : allowed;
  for (int i = 0; i < ringCount_; ++i) {
    Ring& r = rings_[i];
    if (r.next < cn - .5) r.next = cn + .05 + i * .03;
    while (r.next < cn + .25) {
      const int s0 = r.step;
      const bool act = i < mRevealed_ && i < allowed && !r.muted, h = act && isHit(i, s0);
      emitAt(r.next, ALT_EV_RING, i, s0, h ? 1 : 0);
      if (h && running_ && built_) {
        const double fr = harmFreq(r.hs[(s0 + r.rot) % r.hn]);
        const bool first = ((s0 + r.rot) % r.M) == 0;
        mallet(fr, r.next, (first ? 1 : .72) * (1.15 - i * .07), r.pan * (s0 % 2 ? 1 : -1));
      }
      r.step = (s0 + 1) % r.M;
      r.next += r.stepBase / speed();
    }
  }
  stAcc_ += dt;
  if (stAcc_ > 1) stAcc_ = 0;
}

// ---------------------------------------------------------------------------------------
// the thinking ocean (L542-L586, L853-L860)
int World::solMidi(int deg, int oct, bool blue) const {
  const int* iv = blue ? kBlueIv : kRedIv;
  return modeRoot() + 12 + iv[mod(deg, 6)] + floorDiv(deg, 6) * 12 + oct;
}

bool World::isBlue() { return dice() < std::min(1.0, std::max(0.0, (S_.e[kSolaris].p[kAxis] - .35) / .3)); }

void World::solNote(double midi, double t, wa::StereoPannerNode& pan, double panV, double lvl, bool blue) {
  traceCall("solNote", {midi, t, panV, lvl, blue ? 1.0 : 0.0});
  const EnvState& p = S_.e[kSolaris];
  const double fr = mtof(midi), det = (dice() * 2 - 1) * p.p[kWind] * 10, gT = 1 + p.p[kPlasma] * 2.2;
  const double bend = (80 + p.p[kPlasma] * 420) * (dice() < .6 ? -1 : .6);
  auto& vib = osc(OscType::Sine, 4.6);
  auto& vg = g(0);
  vg.gain.setValueAtTime(0, t);
  vg.gain.linearRampToValueAtTime(static_cast<float>(5 + p.p[kWind] * 14), t + gT + 1);
  vib.connect(vg);
  vib.start(t);
  vib.stop(t + 16);
  // viscous brass: every note slides in like bending plasma
  auto& lp = f(LP, fr, 1.4);
  auto& e = g(0);
  const double L = (blue ? .045 : .08) * lvl;
  lp.frequency.setValueAtTime(static_cast<float>(fr * .7), t);
  lp.frequency.linearRampToValueAtTime(static_cast<float>(fr * (blue ? 2.2 : 3.6)), t + gT + .6);
  lp.frequency.setTargetAtTime(static_cast<float>(fr * (blue ? 1.4 : 2)), t + gT + .8, 2);
  e.gain.setValueAtTime(0, t);
  e.gain.linearRampToValueAtTime(static_cast<float>(L), t + 1.3 + p.p[kPlasma]);
  e.gain.setValueAtTime(static_cast<float>(L), t + 3.6);
  e.gain.setTargetAtTime(0, t + 3.6, 2.2);
  for (int s : {-1, 1}) {
    auto& o = osc(OscType::Sawtooth, fr);
    const double d0 = det + s * (6 + p.p[kWind] * 10);
    o.detune.setValueAtTime(static_cast<float>(d0 + bend), t);
    o.detune.linearRampToValueAtTime(static_cast<float>(d0), t + gT);
    vg.connect(o.detune);
    o.connect(lp);
    o.start(t);
    o.stop(t + 15);
  }
  lp.connect(e).connect(pan);
  // wordless choir, 'aah' under the red sun, 'ooh' under the blue
  auto& ch = g(0);
  const double CL = (blue ? .06 : .035) * lvl;
  auto& fm = g(1);
  ch.gain.setValueAtTime(0, t);
  ch.gain.linearRampToValueAtTime(static_cast<float>(CL), t + 2.8);
  ch.gain.setValueAtTime(static_cast<float>(CL), t + 4.5);
  ch.gain.setTargetAtTime(0, t + 4.5, 2.6);
  static constexpr double FB[3][3] = {{480, 5, .7}, {860, 6, .4}, {2800, 9, .12}};
  static constexpr double FR[3][3] = {{700, 5, .6}, {1150, 6, .4}, {2600, 8, .14}};
  for (const auto& q : blue ? FB : FR) {
    auto& bp = f(BP, q[0], q[1]);
    auto& bg = g(q[2]);
    fm.connect(bp).connect(bg).connect(ch);
  }
  for (int i = 0; i < 2; ++i) {
    const double m = i ? 1.5 : 1;
    auto& o = osc(OscType::Sawtooth, fr * m);
    o.detune.setValueAtTime(static_cast<float>(det + i * 4 + bend * .5), t);
    o.detune.linearRampToValueAtTime(static_cast<float>(det + i * 4), t + gT);
    vg.connect(o.detune);
    o.connect(fm);
    o.start(t);
    o.stop(t + 16);
  }
  ch.connect(pan);
}

void World::boom(double t, double lvl) {
  traceCall("boom", {t, lvl});
  auto& o = osc(OscType::Sine, 440);
  auto& e = g(0);
  const double b = 48 + dice() * 18;
  auto& out = g(1);
  out.connect(*A_.tapeIn);
  out.connect(g(.5)).connect(*A_.revIn);
  o.frequency.setValueAtTime(static_cast<float>(b * 1.5), t);
  o.frequency.exponentialRampToValueAtTime(static_cast<float>(b), t + .3);
  e.gain.setValueAtTime(0, t);
  e.gain.linearRampToValueAtTime(static_cast<float>(.2 * lvl), t + .03);
  e.gain.exponentialRampToValueAtTime(.0001f, t + 3.8);
  o.connect(e).connect(out);
  o.start(t);
  o.stop(t + 4);
  auto& s = noiseSrc();
  auto& lp = f(LP, 260);
  auto& ne = g(0);
  ne.gain.setValueAtTime(0, t);
  ne.gain.linearRampToValueAtTime(static_cast<float>(.12 * lvl), t + .02);
  ne.gain.exponentialRampToValueAtTime(.0001f, t + .7);
  s.connect(lp).connect(ne).connect(out);
  s.start(t, dice() * 3);
  s.stop(t + .8);
}

void World::playSol(int i, double t, const Mimo* im) {
  wa::Context::VoiceScope voice(c_);
  const Orb& v = V_[i];
  const bool blue = isBlue();
  solNote(solMidi(v.deg, v.oct, blue), t, panner(v.pan), v.pan, 1, blue);
  if (i < 2 && dice() < .5) boom(t + .3, .8);
  if (im) solNote(solMidi(v.deg + im->step, v.oct + im->o, blue), t + im->dl, panner(-v.pan), -v.pan, .55, blue);
}

void World::respond(double t) {
  wa::Context::VoiceScope voice(c_);
  const bool blue = isBlue();
  struct R3 { int d, o; double pn; };
  for (const R3& q : {R3{0, -12, -.4}, R3{3, -12, .4}, R3{0, 0, 0}})
    solNote(solMidi(q.d, q.o, blue), t, panner(q.pn), q.pn, .45, blue);
}

// guestPlan() and deformWord() (L570-L575), on code points as [...w] gives them.
void World::guestPlan() {
  static const std::u16string VOW = u"aeiouàèéìòù";
  const EnvState& p = S_.e[kSolaris];
  const double d = std::min(1.0, guestN_ * .12 + elapsed_ / ((S_.session ? S_.session : 60) * 60.0) * .6);
  // code points of w
  std::u16string cps[64];
  int ncp = 0;
  for (size_t i = 0; i < guestSeed_.size() && ncp < 64;) {
    const char16_t c = guestSeed_[i];
    const size_t len = (c >= 0xD800 && c < 0xDC00 && i + 1 < guestSeed_.size()) ? 2 : 1;
    cps[ncp++] = guestSeed_.substr(i, len);
    i += len;
  }
  const auto isVow = [](const std::u16string& ch) { return ch.size() == 1 && VOW.find(ch[0]) != std::u16string::npos; };
  int letters[9];
  int nl = 0;
  for (int i = 0; i < ncp && nl < 9; ++i) if (guestLetters_ >> i & 1) letters[nl++] = i;
  int sh = 0;
  if (d > .3 && dice() < d) sh = dice() < .5 ? 2 : -2;
  const int count = nl ? nl : 1;
  guestLen_ = count;
  guestTotal_ = 0;
  for (int i = 0; i < count; ++i) {
    const std::u16string ch = nl ? cps[letters[i]] : std::u16string(u"o");
    const bool v = isVow(ch);
    int deg = (static_cast<int>(ch[0]) + i * 3) % 6;
    if (dice() < d * .5) deg += dice() < .5 ? 1 : -1;
    const double dur = (v ? 1.7 : 1) * (1 + (dice() - .5) * d) * (1 + p.p[kSlow] * .6);
    guest_[i] = {deg + sh, v ? 12 : 0, dur};
  }
  // deformWord(w, d)
  {
    std::u16string a[64];
    for (int i = 0; i < ncp; ++i) a[i] = cps[i];
    const int n = static_cast<int>(jsRound(d * ncp * .35));
    for (int i = 0; i < n; ++i) {
      const int j = static_cast<int>(std::floor(dice() * (ncp - 1)));
      // a[j+1] may be past the end (undefined !== ' ' is true): swapping then appends nothing
      if (j >= 0 && a[j] != u" " && (j + 1 >= ncp || a[j + 1] != u" ")) {
        if (j + 1 < ncp) std::swap(a[j], a[j + 1]);
      }
    }
    if (d > .5)
      for (int i = 0; i < ncp; ++i)
        if (isVow(a[i]) && dice() < d * .3) a[i] = std::u16string(1, VOW[static_cast<size_t>(std::floor(dice() * 5))]);
    guestWord_.clear();
    for (int i = 0; i < ncp; ++i) guestWord_ += a[i];
  }
  for (int i = 0; i < guestLen_; ++i) guestTotal_ += guest_[i].dur;
  guestD_ = d;
}

void World::guestVoice(double t) {
  traceCall("guestVoice", {guestD_, guestTotal_, t});
  wa::Context::VoiceScope voice(c_);
  const EnvState& p = S_.e[kSolaris];
  const bool blue = p.p[kAxis] > .5;
  auto& pan = panner(0);
  const double tc = .12 + p.p[kPlasma] * .35;
  auto& o1 = osc(OscType::Sawtooth, 440);
  auto& o2 = osc(OscType::Sine, 440);
  auto& e = g(0);
  auto& fm = g(1);
  auto& sg = g(.25);
  static constexpr double F[3][3] = {{600, 5, .7}, {1000, 6, .45}, {2700, 9, .12}};
  for (const auto& q : F) {
    auto& bp = f(BP, q[0], q[1]);
    auto& bg = g(q[2]);
    fm.connect(bp).connect(bg).connect(e);
  }
  o1.connect(fm);
  o2.connect(sg).connect(e);
  auto& wob = osc(OscType::Sine, 440);
  auto& wg = g(4 + guestD_ * 22);
  wob.frequency.setValue(static_cast<float>(.3 + dice() * .4));
  wob.connect(wg);
  wg.connect(o1.detune);
  wg.connect(o2.detune);
  double tt = t + .1;
  for (int i = 0; i < guestLen_; ++i) {
    const double fq = mtof(solMidi(guest_[i].deg, guest_[i].oct - 12, blue));
    if (i == 0) { o1.frequency.setValueAtTime(static_cast<float>(fq), tt); o2.frequency.setValueAtTime(static_cast<float>(fq / 2), tt); }
    else { o1.frequency.setTargetAtTime(static_cast<float>(fq), tt, tc); o2.frequency.setTargetAtTime(static_cast<float>(fq / 2), tt, tc); }
    tt += guest_[i].dur;
  }
  e.gain.setValueAtTime(0, t);
  e.gain.linearRampToValueAtTime(.07f, t + 1.4);
  e.gain.setValueAtTime(.07f, tt);
  e.gain.setTargetAtTime(0, tt, 1.6);
  e.connect(pan);
  for (wa::OscillatorNode* o : {&o1, &o2, &wob}) { o->start(t); o->stop(tt + 8); }
}

void World::symPlay(const int* seq, int n, double t) {
  wa::Context::VoiceScope voice(c_);
  const bool blue = isBlue();
  for (int i = 0; i < n; ++i) {
    const double pn = (static_cast<double>(i) / (n - 1)) * 1.2 - .6;
    solNote(solMidi(seq[i], 0, blue), t + i * 1.3, panner(pn), pn, .45, blue);
  }
  boom(t, .6);
  boom(t + (n - 1) * 1.3, .6);
}

void World::tickSolaris(double now, double dt) {
  (void)now;
  EnvState& p = S_.e[kSolaris];
  attn_ *= std::exp(-dt / 200);
  if (p.cycle) {
    sunPhase_ += dt / ((7 + p.p[kSlow] * 8) * 60);
    p.p[kAxis] = .5 - .5 * std::cos(2 * kPi * sunPhase_);
    applyAcc_ += dt * .2;
    changed();
  }
  stAcc_ += dt;
  if (stAcc_ > 1) { stAcc_ = 0; applyAcc_ += .5; }
  if (running_) {
    if (p.p[kMemory] > .05 && elapsed_ > nextGuest_) {
      nextGuest_ = elapsed_ + (360 - p.p[kMemory] * 270) * (.75 + dice() * .5);
      guestPlan();
      guestN_++;
      guestVoice(c_.currentTime() + .1);
      const double x = .5 + (dice() - .5) * .3;
      emitAt(c_.currentTime(), ALT_EV_MIMOID, 2, 0, x, .35, guestTotal_ + 6, 0);
      emit(ALT_EV_GUEST, kSolaris, guestD_ < .25 ? 0 : guestD_ < .6 ? 1 : 2);
    }
    if (p.p[kMimo] > .15 && elapsed_ > nextSym_) {
      nextSym_ = elapsed_ + 300 + dice() * 240;
      // symPlan() (L585)
      const int s = static_cast<int>(std::floor(dice() * 3));
      int a[4];
      a[0] = s;
      a[1] = a[0] + 1 + static_cast<int>(std::floor(dice() * 2));
      a[2] = a[1] + 1 + static_cast<int>(std::floor(dice() * 2));
      a[3] = a[2] + 2;
      const int seq[7] = {a[0], a[1], a[2], a[3], a[2], a[1], a[0]};
      symPlay(seq, 7, c_.currentTime() + .1);
      const double x = .3 + dice() * .4;
      emitAt(c_.currentTime(), ALT_EV_MIMOID, 1, 0, x, .45, 7 * 1.3 + 10, 0);
    }
  }
}

}  // namespace alt
