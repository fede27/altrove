#include "world.h"

#include <algorithm>
#include <cmath>
#include <cstring>

#include "core/js_math.h"
#include "world/impulse.h"

namespace alt {

using namespace ref;
using wa::BiquadType;
using wa::OscType;

namespace {
enum TimerKind { kTimerRegen = 1, kTimerRegenSwap = 2 };
constexpr double kNoiseSeconds = 4;
constexpr double kPi = 3.141592653589793;
double phaseOf(double a) { return std::acos(1 - 2 * std::min(1.0, std::max(0.0, a))) / (2 * kPi); }
}  // namespace

World::World(wa::Context& ctx, uint32_t diceSeed, uint32_t noiseSeed)
    : c_(ctx), dice_(diceSeed), noise_(noiseSeed), S_(State::defaults()) {
  glides_.reserve(64);
  timers_.reserve(16);
  curveScratch_.resize(1024);
  guestSeed_.reserve(64);
  guestWord_.reserve(64);
}

World::~World() = default;

void World::emit(int type, int env, int a, int b, double x, double y) {
  if (!events_) return;
  AltEvent e{};
  e.type = type; e.env = env; e.a = a; e.b = b; e.time = c_.currentTime(); e.x = x; e.y = y;
  events_->push(e);
}

void World::emitAt(double time, int type, int a, int b, double x, double y, double z, double w, double u) {
  if (!events_) return;
  AltEvent e{};
  e.type = type; e.env = S_.env; e.a = a; e.b = b; e.time = time; e.x = x; e.y = y; e.z = z; e.w = w; e.u = u;
  events_->push(e);
}

void World::traceCall(const char* fn, std::initializer_list<double> args) {
  if (trace_) trace_->call(k_, fn, args.begin(), static_cast<int>(args.size()));
}

double World::speed() const { return 1.6 * std::pow(.28, P(kSlow)); }

// clk() (L523): audio time while playing, the tick clock otherwise.
double World::clk() const { return running_ && built_ ? c_.currentTime() : now_; }

int World::modeRoot() const { return mode().root; }

// pickNote(r, m) (L271): uses the *current* environment, as the reference does.
double World::pickNote(Rng& r, const Mode& m) {
  const int k = m.iv[static_cast<int>(std::floor(r() * m.ivCount))];
  const double o = r();
  if (S_.env == kMare) return m.root + k + (o < .22 ? -12 : o > .88 ? 12 : 0);
  return m.root + 12 + k + (o < .18 ? -12 : o > .82 ? 12 : 0);
}

double World::pickNoteDice(const Mode& m) { return pickNote(dice_, m); }

// ---------------------------------------------------------------------------------------
// Node helpers: the reference's A.g, A.f, osc and panner (L296-L298, L397).
wa::GainNode& World::g(double v) { return c_.gain(static_cast<float>(v)); }
wa::BiquadNode& World::f(BiquadType t, double fr) { return c_.biquad(t, static_cast<float>(fr)); }
wa::BiquadNode& World::f(BiquadType t, double fr, double q) { return c_.biquad(t, static_cast<float>(fr), static_cast<float>(q)); }
wa::OscillatorNode& World::osc(OscType t, double fr) { return c_.osc(t, static_cast<float>(fr)); }
wa::BufferSourceNode& World::noiseSrc() { return c_.bufferSource(A_.noise.get()); }

// ---------------------------------------------------------------------------------------
// dream() (L272-L285)
void World::dream() {
  const int env = S_.env;
  const EnvDef& E = kEnvs[env];
  Rng r(seedHash_[env]);
  modeIndex_ = static_cast<int>(std::floor(r() * E.modeCount));
  const Mode& md = E.modes[modeIndex_];
  Orb old[8];
  const int oldCount = vCount_;
  const bool sameEnv = vEnv_ == env;
  std::copy(V_, V_ + 8, old);
  vCount_ = E.baseCount;
  for (int i = 0; i < E.baseCount; ++i) {
    Orb o;
    o.period = E.base[i] * (.82 + r() * .36);
    o.pos = r();
    o.note = pickNote(r, md);
    o.pan = (r() * 2 - 1) * .75;
    o.bell = r() < .5;
    o.bx = .1 + jsMod(i * .618 + r() * .25, 1) * .8;
    o.bp = .16 + r() * .72;
    o.muted = i < oldCount && sameEnv ? old[i].muted : false;
    V_[i] = o;
  }
  vEnv_ = env;
  if (env == kGiardino) {
    Rng r3 = Rng::fromNumber(static_cast<double>(seedHash_[env]) + 23);
    double pos[8][2];
    int np = 0;
    for (int i = 0; i < vCount_; ++i) {
      double bx, by;
      int n = 0;
      for (;;) {
        bx = .12 + r3() * .66;
        by = .16 + r3() * .62;
        ++n;
        bool clash = false;
        for (int j = 0; j < np; ++j) if (std::hypot((pos[j][0] - bx) * 1.4, pos[j][1] - by) < .24) clash = true;
        if (!(n < 80 && (clash || std::hypot((bx - .86) * 1.4, by - .8) < .26))) break;
      }
      pos[np][0] = bx;
      pos[np][1] = by;
      ++np;
      V_[i].bx = bx;
      V_[i].bp = by;
      V_[i].sr = .75 + r3() * .6;
    }
  }
  if (env == kEscher) { Rng r4 = Rng::fromNumber(static_cast<double>(seedHash_[env]) + 41); buildEsc(r4); }
  if (env == kLofi) { Rng r5 = Rng::fromNumber(static_cast<double>(seedHash_[env]) + 53); buildLofi(r5); }
  if (env == kMandala) { Rng r6 = Rng::fromNumber(static_cast<double>(seedHash_[env]) + 11); buildRings(r6); }
  if (env == kSolaris) {
    Rng r2 = Rng::fromNumber(static_cast<double>(seedHash_[env]) + 7);
    for (int i = 0; i < vCount_; ++i) {
      V_[i].deg = static_cast<int>(std::floor(r2() * 6));
      const double o = r2();
      V_[i].oct = o < .25 ? -12 : o > .85 ? 12 : 0;
    }
  }
  emit(ALT_EV_DREAM, env, modeIndex_);
  if (built_) retune();
}

// ---------------------------------------------------------------------------------------
// initAudio() (L294-L360): the static graph, in the reference's order (dice included).
wa::BufferSourceNode& World::src(double rate) {
  auto& s = c_.bufferSource(A_.noise.get());
  s.loop = true;
  s.playbackRate.setValue(static_cast<float>(rate));
  s.start(0, dice() * 3);
  return s;
}

void World::initAudio() {
  wa::Context& c = c_;
  Graph& a = A_;
  const int env = S_.env;
  const auto LP = BiquadType::Lowpass, HP = BiquadType::Highpass, BP = BiquadType::Bandpass;

  a.bus = &g(1); a.dry = &g(.8); a.revIn = &g(1); a.conv = &c.convolver(); a.wet = &g(.5);
  a.echo = &c.delay(4); a.echo->delayTime.setValue(1.37f); a.echoFb = &g(.4); a.eLp = &f(LP, 2200);
  auto& eOut = g(.2);
  a.tapeIn = &g(1); a.tape = &c.delay(.2); a.tape->delayTime.setValue(.03f); a.shaper = &c.waveShaper(); a.drive = -1;
  a.tapeLp = &f(LP, 15000, .4); a.fog = &f(LP, 9000, .5); a.arc = &g(0); a.master = &g(.7);
  auto& comp = c.compressor();
  comp.threshold.setValue(-20); comp.ratio.setValue(3); comp.attack.setValue(.05f); comp.release.setValue(.8f);
  a.echoIn = &g(1);
  a.bus->connect(*a.dry).connect(*a.tapeIn);
  a.bus->connect(*a.revIn);
  a.bus->connect(*a.echoIn).connect(*a.echo);
  a.echo->connect(*a.eLp).connect(*a.echoFb).connect(*a.echo);
  a.eLp->connect(eOut);
  eOut.connect(*a.tapeIn);
  eOut.connect(*a.revIn);
  a.irLen = 3 + P(kUmid) * 9;
  {
    auto ir = makeImpulse(c.sampleRate(), a.irLen, noise_);
    a.conv->swapKernel(wa::ConvolverKernel::fromBuffer(*ir, true));
  }
  a.revIn->connect(*a.conv).connect(*a.wet).connect(*a.tapeIn);
  a.tapeIn->connect(*a.tape).connect(*a.shaper).connect(*a.tapeLp).connect(*a.fog).connect(*a.arc).connect(*a.master).connect(comp).connect(c.destination());
  auto& wow = osc(OscType::Sine, .37);
  auto& flut = osc(OscType::Sine, 5.3);
  a.wowG = &g(0); a.flutG = &g(0);
  wow.connect(*a.wowG).connect(a.tape->delayTime);
  flut.connect(*a.flutG).connect(a.tape->delayTime);
  wow.start(0); flut.start(0);

  const int len = static_cast<int>(c.sampleRate() * kNoiseSeconds);
  a.noise = wa::AudioBuffer::make(2, len, c.sampleRate());
  for (int ch = 0; ch < 2; ++ch) { float* d = a.noise->data[ch].data(); for (int i = 0; i < len; ++i) d[i] = static_cast<float>(noise_() * 2 - 1); }

  a.envT = &g(env == kTerminal ? 1 : 0); a.envM = &g(env == kMare ? 1 : 0);
  a.envT->connect(*a.fog); a.envM->connect(*a.fog);
  auto& envMrev = g(.35); a.envM->connect(envMrev).connect(*a.revIn);
  // terminal atmosphere
  a.rainG = &g(0);
  src(1).connect(f(HP, 900)).connect(f(LP, 6500)).connect(*a.rainG).connect(*a.envT);
  a.rainG->connect(g(.25)).connect(*a.revIn);
  a.drops = &g(1); a.drops->connect(*a.envT);
  a.humG = &g(0);
  src(.3).connect(f(LP, 110, .7)).connect(*a.humG).connect(*a.envT);
  // sea atmosphere
  a.rumbleG = &g(0);
  src(.22).connect(f(LP, 120, .6)).connect(*a.rumbleG).connect(*a.envM);
  a.lapBus = &g(1); a.lapBus->connect(*a.envM);
  // strange loop
  a.envE = &g(env == kEscher ? 1 : 0); a.envE->connect(*a.tapeIn); a.envE->connect(g(.6)).connect(*a.revIn);
  // moss garden
  a.envG = &g(env == kGiardino ? 1 : 0); a.envG->connect(*a.fog); a.envG->connect(g(.35)).connect(*a.revIn);
  a.gRainG = &g(0);
  src(1).connect(f(HP, 1500)).connect(f(LP, 7000)).connect(*a.gRainG).connect(*a.envG);
  {
    auto& sbp = f(BP, 700, 1.5);
    a.streamG = &g(0);
    src(.6).connect(sbp).connect(*a.streamG).connect(*a.envG);
    for (auto [fqz, d] : {std::pair<double, double>{.7, 220}, {1.9, 120}}) {
      auto& l = osc(OscType::Sine, fqz);
      auto& lg = g(d);
      l.connect(lg).connect(sbp.frequency);
      l.start(0);
    }
  }
  // patient circle: natural harmonics with slow beating
  a.envD = &g(env == kMandala ? 1 : 0); a.envD->connect(*a.tapeIn); a.envD->connect(g(.5)).connect(*a.revIn);
  a.mdLvl = &g(0); a.mdLvl->connect(*a.envD);
  a.mdO.clear();
  for (int h = 1; h <= 7; ++h) {
    const double amp = 1 / std::pow(h, .8);
    auto& gg = g(.5 * amp);
    gg.connect(*a.mdLvl);
    auto& l = osc(OscType::Sine, .008 + dice() * .03);
    auto& lg = g(.42 * amp);
    l.connect(lg).connect(gg.gain);
    l.start(0);
    for (int j = 0; j < 2; ++j) {
      auto& o = osc(OscType::Sine, 55.0 * h);
      o.detune.setValue(static_cast<float>(j ? 2.5 + h * .7 : 0));
      o.connect(gg);
      o.start(0);
      a.mdO.push_back({&o, h});
    }
  }
  a.envS = &g(env == kSolaris ? 1 : 0); a.envS->connect(*a.fog); a.envS->connect(g(.4)).connect(*a.revIn);
  {
    auto& pbp = f(BP, 220, 2);
    a.plasmaG = &g(0);
    src(.4).connect(pbp).connect(*a.plasmaG).connect(*a.envS);
    auto& pl = osc(OscType::Sine, .045);
    auto& plg = g(90);
    pl.connect(plg).connect(pbp.frequency);
    pl.start(0);
    auto& ibp = f(BP, 4200, 3);
    a.iceG = &g(0);
    src(1).connect(ibp).connect(*a.iceG).connect(*a.envS);
    auto& il = osc(OscType::Sine, .07);
    auto& ilg = g(1200);
    il.connect(ilg).connect(ibp.frequency);
    il.start(0);
  }
  // shared air
  {
    auto& wbp = f(BP, 500, 1.3);
    a.windG = &g(0);
    src(.5).connect(wbp).connect(*a.windG).connect(*a.fog);
    auto& wl = osc(OscType::Sine, .06);
    auto& wlg = g(320);
    wl.connect(wlg).connect(wbp.frequency);
    wl.start(0);
  }
  a.hissG = &g(0);
  src(1).connect(f(HP, 5000)).connect(*a.hissG).connect(*a.arc);
  // drone
  {
    auto& dMix = g(1);
    auto& dAmp = g(.65);
    a.dLp = &f(LP, 400, .7);
    auto& dLvl = g(.13);
    dMix.connect(dAmp).connect(*a.dLp).connect(dLvl);
    dLvl.connect(*a.tapeIn);
    dLvl.connect(g(.6)).connect(*a.revIn);
    auto& br = osc(OscType::Sine, .1);
    auto& brg = g(.3);
    br.connect(brg).connect(dAmp.gain);
    br.start(0);
    auto& l2 = osc(OscType::Sine, .031);
    auto& l2g = g(120);
    l2.connect(l2g).connect(a.dLp->frequency);
    l2.start(0);
    a.sawG = &g(.2); a.sinG = &g(.4); a.subG = &g(0); a.hiG = &g(1);
    a.sawG->connect(dMix); a.sinG->connect(dMix); a.subG->connect(dMix); a.hiG->connect(*a.sinG);
    const int root = kEnvs[env].modes[modeIndex_].root;
    struct D { OscType t; int m; int s; wa::GainNode* to; double gv; };
    const D defs[] = {{OscType::Sawtooth, -12, -1, a.sawG, .5}, {OscType::Sawtooth, -12, 1, a.sawG, .5},
                      {OscType::Sawtooth, -5, -1, a.sawG, .35}, {OscType::Sawtooth, -5, 1, a.sawG, .35},
                      {OscType::Sine, -12, 0, a.sinG, .6}, {OscType::Sine, 0, 0, a.hiG, .3},
                      {OscType::Sine, 7, 0, a.hiG, .16}, {OscType::Sine, -24, 0, a.subG, .9}};
    a.dO.clear();
    for (const D& d : defs) {
      auto& o = osc(d.t, mtof(root + d.m));
      auto& og = g(d.gv);
      o.connect(og).connect(*d.to);
      o.start(0);
      a.dO.push_back({&o, d.m, d.s});
    }
  }
  // lo-fi room: instruments -> depth lowpass -> level -> gate; music bus breathes at depth
  a.envL = &g(env == kLofi ? 1 : 0); a.lIn = &g(1); a.lLp = &f(LP, 11000, .5); a.lLvl = &g(1); a.lRevG = &g(.12);
  a.lIn->connect(*a.lLp).connect(*a.lLvl).connect(*a.envL);
  a.envL->connect(*a.tapeIn);
  a.envL->connect(*a.lRevG).connect(*a.revIn);
  a.lDrum = &g(1); a.lMus = &g(1); a.lAir = &g(1); a.secLp = &f(LP, 18000, .7);
  a.lMus->connect(*a.secLp).connect(*a.lIn);
  a.lAir->connect(*a.lIn);
  {
    const int n = 65536;
    std::vector<float> cv(n);
    const double st = std::pow(2, 9);
    for (int i = 0; i < n; ++i) cv[i] = static_cast<float>(jsRound((static_cast<double>(i) / (n - 1) * 2 - 1) * st) / st);
    auto& cr = c.waveShaper();
    cr.setCurve(cv);
    a.lDrum->connect(cr).connect(f(LP, 10500, .5)).connect(*a.lIn);
  }
  a.lRh = &g(1);
  {
    auto& rls = f(BiquadType::Lowshelf, 220);
    rls.gain.setValue(3);
    auto& rlp = f(LP, 5200, .5);
    a.lRh->connect(rls).connect(rlp);
    a.trL = &g(.85); a.trR = &g(.85);
    auto& pL = c.panner(-.6f);
    auto& pR = c.panner(.6f);
    rlp.connect(*a.trL).connect(pL).connect(*a.lMus);
    rlp.connect(*a.trR).connect(pR).connect(*a.lMus);
    a.trO = &osc(OscType::Sine, 4.3); a.trD = &g(.25);
    auto& inv = g(-1);
    a.trO->connect(*a.trD);
    a.trD->connect(a.trL->gain);
    a.trD->connect(inv).connect(a.trR->gain);
    a.trO->start(0);
  }
  a.lBs = &g(1);
  a.lBs->connect(f(LP, 1400, .5)).connect(*a.lMus);
  a.vinG = &g(0);
  src(1).connect(f(HP, 1800)).connect(f(LP, 6000)).connect(*a.vinG).connect(*a.lAir);
  a.lRainG = &g(0);
  src(.9).connect(f(HP, 1100)).connect(f(LP, 5200)).connect(*a.lRainG).connect(*a.lAir);
  a.lBreathF = &f(LP, 300, .5); a.lBreathN = &g(0);
  src(.5).connect(*a.lBreathF).connect(*a.lBreathN).connect(*a.lAir);
  a.lSub = &osc(OscType::Sine, mtof(tonicBass())); a.lSubG = &g(0);
  a.lSub->connect(*a.lSubG).connect(*a.lIn);
  a.lSub->start(0);
  built_ = true;
  retune();
  apply();
}

void World::load(const State& s, const uint32_t seedHashes[kEnvCount]) {
  S_ = s;
  std::copy(seedHashes, seedHashes + kEnvCount, seedHash_);
  if (!guestFromDart_) {  // a fallback until Dart sends the exact JS lowercase (ALT_CMD_SET_GUEST)
    guestSeed_ = S_.seed(kSolaris);
    guestLetters_ = 0;
    for (size_t i = 0, cp = 0; i < guestSeed_.size(); ++cp) {
      char16_t& ch = guestSeed_[i];
      if (ch >= u'A' && ch <= u'Z') ch = static_cast<char16_t>(ch + 32);
      const bool letter = (ch >= u'a' && ch <= u'z') || (ch >= 0xC0 && ch != 0xD7 && ch != 0xF7);
      if (letter && cp < 64) guestLetters_ |= uint64_t{1} << cp;
      i += (ch >= 0xD800 && ch < 0xDC00 && i + 1 < guestSeed_.size()) ? 2 : 1;
    }
  }
  sunPhase_ = phaseOf(S_.e[kSolaris].p[kAxis]);  // L937: sunPhase=phaseOf(S.e.solaris.axis) at startup
  dream();
  initAudio();
  changed();
}

// ---------------------------------------------------------------------------------------
// retune() (L361)
void World::retune() {
  const double n = c_.currentTime();
  A_.lSub->frequency.setTargetAtTime(static_cast<float>(mtof(tonicBass())), n, 2);
  if (S_.env == kEscher) { escRetune(); return; }
  const int root = modeRoot();
  if (S_.env == kMandala) {
    const double f0 = mtof(root - 12);
    for (auto& d : A_.mdO) d.o->frequency.setTargetAtTime(static_cast<float>(f0 * d.h), n, 3);
  }
  for (auto& d : A_.dO) d.o->frequency.setTargetAtTime(static_cast<float>(mtof(root + d.m)), n, 3);
}

// regen(L) (L362): the reverb's impulse response follows the room size.
void World::regen(double L) {
  A_.irLen = L;
  auto& w = A_.wet->gain;
  const double n = c_.currentTime();
  w.cancelScheduledValues(n);
  w.setTargetAtTime(0, n, .08);
  pendingRegenL_ = L;
  if (jobs_) jobs_->requestImpulse(L);
  addTimer(380, kTimerRegenSwap, L);
}

// apply() (L370-L396)
void World::apply() {
  if (!built_) return;
  Graph& A = A_;
  const double n = c_.currentTime();
  auto T = [n](wa::AudioParam& p, double v, double tc = .6) { p.setTargetAtTime(static_cast<float>(v), n, tc); };
  const EnvState& t = S_.e[kTerminal];
  const EnvState& m = S_.e[kMare];
  const int env = S_.env;
  const bool sea = env == kMare, sol = env == kSolaris, lf = env == kLofi;
  const double fmax = sea ? 5200 : sol ? 9000 * (.5 + .5 * attn_) : 14000;
  T(A.fog->frequency, fmax * std::pow(380 / fmax, P(kFog)), sol ? 2 : .6);
  T(A.eLp->frequency, sea ? 1100 : sol ? 1600 : 2200);
  T(A.dry->gain, .85 - P(kUmid) * .35);
  T(A.echoFb->gain, .28 + P(kUmid) * .27);
  if (A.wet->gain.value() > .05) T(A.wet->gain, .18 + P(kUmid) * .62);
  T(A.windG->gain, .003 + P(kWind) * (sea ? .035 : lf ? .006 : .045));
  const double d = 4 + P(kWind) * 16;
  for (auto& o : A.dO) if (o.s) T(o.o->detune, o.s * d, 2);
  T(A.subG->gain, sea ? .35 + .25 * P(kAxis) : sol ? .3 : 0, 2);
  T(A.hiG->gain, sea ? .35 : sol ? .6 : env == kEscher || lf ? 0 : 1, 2);
  if (sea) { T(A.sawG->gain, .015 + P(kAxis) * .04, 1.5); T(A.sinG->gain, .5, 1.5); T(A.dLp->frequency, 150 + (1 - P(kAxis)) * 160, 2); }
  else if (env == kEscher) { T(A.sawG->gain, 0, 2); T(A.sinG->gain, .22, 2); T(A.dLp->frequency, 320, 2); }
  else if (env == kGiardino) { T(A.sawG->gain, .02, 2); T(A.sinG->gain, .3, 2); T(A.dLp->frequency, 260, 2); }
  else if (env == kMandala) { T(A.sawG->gain, 0, 2); T(A.sinG->gain, 0, 2); }
  else if (lf) { T(A.sawG->gain, 0, 2); T(A.sinG->gain, .015 + .09 * P(kAxis), 3); T(A.dLp->frequency, 200, 2); }
  else if (sol) { T(A.sawG->gain, .08 + (1 - P(kAxis)) * .1, 3); T(A.sinG->gain, .4, 2); T(A.dLp->frequency, 200 + (1 - P(kAxis)) * 380, 3); }
  else { T(A.sawG->gain, .06 + P(kAxis) * .26, 1.5); T(A.sinG->gain, .45 - .25 * P(kAxis), 1.5); T(A.dLp->frequency, 240 + P(kAxis) * 620, 2); }
  T(A.rainG->gain, t.p[kRain] * .06);
  T(A.humG->gain, .002 + t.p[kAxis] * .05, 1.5);
  T(A.rumbleG->gain, .008 + m.p[kWaves] * .06 * (.55 + .6 * m.p[kAxis]), 1.5);
  T(A.envT->gain, env == kTerminal ? 1 : 0, 1.4);
  T(A.envM->gain, sea ? 1 : 0, 1.4);
  T(A.envS->gain, sol ? 1 : 0, 1.4);
  const bool man = env == kMandala;
  T(A.envD->gain, man ? 1 : 0, 1.6);
  T(A.mdLvl->gain, S_.e[kMandala].p[kDrone] * .11, 2);
  T(A.echoIn->gain, man ? .22 : env == kEscher ? .4 : 1, 1);
  T(A.envE->gain, env == kEscher ? 1 : 0, 1.4);
  const EnvState& gp = S_.e[kGiardino];
  T(A.envG->gain, env == kGiardino ? 1 : 0, 1.4);
  T(A.gRainG->gain, gp.p[kRain] * .045, 1.5);
  T(A.streamG->gain, gp.p[kWater] * .02 * (.3 + .7 * gp.p[kAxis]), 1.5);
  const EnvState& so = S_.e[kSolaris];
  T(A.plasmaG->gain, .006 + so.p[kPlasma] * .03, 1.5);
  T(A.iceG->gain, so.p[kAxis] * .004, 2);
  {
    const EnvState& p = S_.e[kLofi];
    const double dd = p.p[kAxis];
    T(A.envL->gain, lf ? 1 : 0, 1.4);
    T(A.lLp->frequency, 11000 * std::pow(850.0 / 11000, std::pow(dd, 1.15)), 1.2);
    T(A.lLvl->gain, .64 - .04 * dd, 1.5);
    T(A.lRevG->gain, .1 + (.25 + .35 * p.p[kUmid]) * dd, 1.5);
    T(A.vinG->gain, p.p[kVinyl] * .01 * (1 - .7 * sm(.5, .9, dd)), 1.5);
    T(A.trD->gain, .26 * (1 - .6 * sm(.4, 1, dd)), 2);
    T(A.trO->frequency, 4.3 - 2.2 * dd, 2);
    T(A.lRainG->gain, p.p[kRain] * .045 * (.35 + .65 * sm(.15, .6, dd)), 1.5);
  }
  T(A.wowG->gain, .0002 + S_.age * .0028 + (lf ? P(kWind) * .0018 : 0));
  T(A.flutG->gain, .00002 + S_.age * .00016);
  T(A.tapeLp->frequency, 16000 * std::pow(2600.0 / 16000, S_.age));
  T(A.hissG->gain, .0015 + S_.age * .018);
  if (std::fabs(S_.age - A.drive) > .04) {
    A.drive = S_.age;
    makeTapeCurve(1 + S_.age * 3.5, curveScratch_.data());
    A.shaper->setCurve(curveScratch_.data(), curveScratch_.size());
  }
  T(A.master->gain, S_.vol * .9, .1);
  const double L = 3 + P(kUmid) * 9;
  if (std::fabs(L - A.irLen) > 1) {
    timers_.erase(std::remove_if(timers_.begin(), timers_.end(), [](const Timer& x) { return x.kind == kTimerRegen; }), timers_.end());
    addTimer(500, kTimerRegen, L);
  }
}

// ---------------------------------------------------------------------------------------
// Timers run on the tick clock, before the tick, as setTimeout does under the harness.
void World::addTimer(double ms, int kind, double arg) { timers_.push_back({k_ * 100.0 + ms, kind, arg}); }

void World::runTimers() {
  const double nowMs = k_ * 100.0;
  for (size_t i = 0; i < timers_.size();) {
    if (timers_[i].atMs > nowMs) { ++i; continue; }
    const Timer t = timers_[i];
    timers_.erase(timers_.begin() + static_cast<long>(i));
    if (t.kind == kTimerRegen) regen(t.arg);
    else if (t.kind == kTimerRegenSwap) regenSwapDue_ = true;
    i = 0;
  }
  if (regenSwapDue_) {
    std::unique_ptr<wa::ConvolverKernel> k;
    if (jobs_) {
      k = jobs_->takeKernel();
    } else {
      auto ir = makeImpulse(c_.sampleRate(), pendingRegenL_, noise_);
      k = wa::ConvolverKernel::fromBuffer(*ir, true);
    }
    if (k) {
      auto old = A_.conv->swapKernel(std::move(k));
      if (jobs_) jobs_->dispose(std::move(old));
      A_.wet->gain.setTargetAtTime(static_cast<float>(.18 + P(kUmid) * .62), c_.currentTime(), .6);
      regenSwapDue_ = false;
    }
  }
}

// ---------------------------------------------------------------------------------------
// tick() (L824-L875)
void World::tick() {
  ++k_;
  now_ = static_cast<double>(k_ * 100) / 1000;
  runTimers();
  const double now = now_, dt = std::min(now - last_, 1.2);
  last_ = now;
  const double sp = speed();
  const int env = S_.env;
  const bool sea = env == kMare, sol = env == kSolaris;
  for (int i = 0; i < vCount_; ++i) {
    Orb& v = V_[i];
    const double np = v.pos + dt * sp / v.period;
    if (std::floor(np) > std::floor(v.pos) && !v.muted) {
      if (sol) {
        if (dice() < .35 + .65 * attn_) {
          emit(ALT_EV_FLASH, env, i);
          const EnvState& p = S_.e[kSolaris];
          Mimo im{};
          bool hasIm = false;
          if (dice() < p.p[kMimo] * .7) {
            im.dl = 4 + dice() * 5;
            static constexpr int steps[4] = {-2, -1, 1, 2};
            im.step = steps[static_cast<int>(std::floor(dice() * 4))];
            im.o = dice() < .3 ? -12 : 0;
            hasIm = true;
            const double seed = dice() * 9;
            emitAt(c_.currentTime() + im.dl, ALT_EV_MIMOID, 0, 0, 1 - v.bx, v.bp, 12 + p.p[kPlasma] * 8, seed);
          }
          if (running_ && built_) playSol(i, c_.currentTime() + .05, hasIm ? &im : nullptr);
        }
      } else if (env == kGiardino) {
        if (dice() > S_.e[kGiardino].p[kMa] * .6) {
          emit(ALT_EV_FLASH, env, i);
          if (running_ && built_) gardenPad(i, c_.currentTime() + .05);
        }
      } else {
        emit(ALT_EV_FLASH, env, i);  // in the sea this is also the ripple (L827)
        if (running_ && built_) {
          if (sea) playSea(i, c_.currentTime() + .05);
          else playTerm(i, c_.currentTime() + .05);
        }
      }
    }
    v.pos = np;
  }
  if (env == kEscher) tickEscher(now, dt);
  if (env == kGiardino) tickGarden(now, dt);
  if (env == kMandala) tickMandala(now, dt);
  if (env == kLofi) loTick(dt);
  if (sol) tickSolaris(now, dt);
  if (sea && now > nextWave_) {
    const EnvState& m = S_.e[kMare];
    const double D = (6 + m.p[kSlow] * 7) * (.8 + dice() * .4);
    const double size = std::min(1.0, m.p[kWaves] * (.6 + dice() * .7));
    emitAt(c_.currentTime(), ALT_EV_WAVE, 0, 0, D, size);
    nextWave_ = now + D * (.55 + dice() * .35);
    if (running_ && built_ && size > .02) seaWave(c_.currentTime() + .05, D, size);
  }

  if (!glides_.empty()) {
    size_t w = 0;
    for (size_t i = 0; i < glides_.size(); ++i) {
      const Glide gl = glides_[i];
      const double u = std::min(1.0, (now - gl.t0) / gl.dur), e = u * u * (3 - 2 * u);
      S_.set(gl.env, gl.key, gl.a + (gl.b - gl.a) * e);
      if (u < 1) glides_[w++] = gl;
    }
    glides_.resize(w);
    applyAcc_ = 1;
    changed();
  }
  if (running_) {
    elapsed_ += dt;
    played_ += dt;
    if (S_.aging && S_.age < .98) {
      S_.age = std::min(.98, S_.age + dt * .85 / ((S_.session ? S_.session : 60) * 60.0));
      applyAcc_ += dt * .5;
      changed();
    }
    if (!sea) {
      const double r = S_.e[kTerminal].p[kRain];
      int n = dice() < r * r * dt * 14 ? 1 : 0;
      if (r > .5 && dice() < dt * r * 4) ++n;
      for (int i = 0; i < n; ++i) {
        const double t = c_.currentTime() + .05 + dice() * .1;
        drop(t, nullptr);
      }
    } else {
      const EnvState& m = S_.e[kMare];
      if (dice() < std::pow(m.p[kLap], 1.5) * dt * 3 * (1 - m.p[kAxis] * .6)) lap(c_.currentTime() + .05);
    }
    if (S_.drift && elapsed_ > nextCard_) {
      nextCard_ = elapsed_ + 150 + dice() * 180;
      card();
    }
    A_.arc->gain.setTargetAtTime(static_cast<float>(arcVal()), c_.currentTime(), 1.5);
    if (S_.session && env != kLofi && elapsed_ >= S_.session * 60) {
      running_ = false;
      ended_ = true;
      A_.arc->gain.setTargetAtTime(0, c_.currentTime(), .8);
      emit(ALT_EV_SESSION_END, env);
    }
  }
  if (applyAcc_ >= .5) {
    applyAcc_ = 0;
    apply();
  }
}

double World::arcVal() const {
  const double fin = std::min(1.0, played_ / 30);
  const int ses = S_.env == kLofi ? 0 : S_.session;
  if (!ses) return fin;
  const double u = elapsed_ / (ses * 60.0);
  return fin * (u > .88 ? std::max(0.0, (1 - u) / .12) : 1);
}

// glide() (L878)
void World::glide(int env, int key, double b, double dur) {
  glides_.erase(std::remove_if(glides_.begin(), glides_.end(), [&](const Glide& g) { return g.key == key && g.env == env; }), glides_.end());
  glides_.push_back({env, key, S_.get(env, key), clampParam(b), now_, dur});
}

// card() (L880-L885)
void World::card() {
  traceCall("card", {});
  const int env = S_.env;
  const EnvDef& E = kEnvs[env];
  const int ci = static_cast<int>(std::floor(dice() * E.cardCount));
  const Card& cd = E.cards[ci];
  if (cd.key != kCardKeyNone) {
    const double cur = S_.get(env, cd.key);
    double dd = cd.delta;
    if (cur + dd > .98 || cur + dd < .02) dd = -dd;
    glide(env, cd.key, cur + dd, 40);
    emit(ALT_EV_CARD, env, ci, dd > 0 ? 1 : -1);
  } else {
    const int vi = static_cast<int>(std::floor(dice() * vCount_));
    if (vi < vCount_) {
      Orb& v = V_[vi];
      if (env == kSolaris) v.deg = static_cast<int>(std::floor(dice() * 6));
      else v.note = pickNoteDice(E.modes[modeIndex_]);
      emit(ALT_EV_FLASH, env, vi);
    } else if (env == kEscher) {
      metaStep(1.25, 0);
    } else if (env == kLofi) {
      loMutate();
    } else if (ringCount_) {
      Ring& r = rings_[static_cast<int>(std::floor(dice() * ringCount_))];
      r.rot = (r.rot + 1 + static_cast<int>(std::floor(dice() * (r.M - 1)))) % r.M;
    }
    emit(ALT_EV_CARD, env, ci, 0);
  }
}

// toggle() (L891-L898)
void World::toggle() {
  running_ = !running_;
  for (int i = 0; i < ringCount_; ++i) rings_[i].next = 0;
  esc_.next = 0;
  lo_.next = 0;
  if (running_) {
    if (ended_) { elapsed_ = 0; ended_ = false; growT_ = 0; mossT_ = 0; }
    apply();
  } else {
    A_.arc->gain.setTargetAtTime(0, c_.currentTime(), .5);
  }
}

// switchEnv() (L911-L915)
void World::switchEnv(int env) {
  if (env == S_.env || env < 0 || env >= kEnvCount) return;
  S_.env = env;
  lo_.next = 0;
  lo_.hold = false;
  glides_.clear();
  attn_ = .6;
  esc_.next = 0;
  growT_ = 0;
  blowStart_ = 0;
  nextGuest_ = elapsed_ + 50;
  nextSym_ = elapsed_ + 200;
  if (env == kSolaris) sunPhase_ = phaseOf(P(kAxis));
  nextWave_ = 0;
  nextCard_ = elapsed_ + 90;
  dream();
  apply();
  changed();
}

// poke() (L936)
void World::poke() {
  const double was = attn_;
  attn_ = 1;
  if (S_.env == kSolaris && running_ && built_ && was < .35 && now_ - lastResp_ > 25) {
    lastResp_ = now_;
    respond(c_.currentTime() + .1);
    emit(ALT_EV_OCEAN, S_.env);
  }
}

// ---------------------------------------------------------------------------------------
// Terminal voices (L397-L419, L441)
wa::StereoPannerNode& World::panner(double v) {
  auto& p = c_.panner(static_cast<float>(v));
  p.connect(*A_.bus);
  return p;
}

// outPan: the pan as a double (the param stores a float), for traces only.
void World::softVoice(double fr, double t, double lvl, double det, wa::StereoPannerNode& out, double outPan, bool deep) {
  traceCall("softVoice", {fr, t, lvl, det, outPan, deep ? 1.0 : 0.0});
  auto& vg = g(0);
  vg.gain.setValueAtTime(0, t);
  vg.gain.linearRampToValueAtTime(static_cast<float>(lvl), t + 2.5);
  vg.gain.setTargetAtTime(0, t + 3.6, 1.8);
  auto& vo = osc(OscType::Sawtooth, fr);
  vo.detune.setValue(static_cast<float>(det + 5));
  vo.connect(f(BiquadType::Bandpass, deep ? 420 : 760, 4)).connect(vg);
  vo.connect(f(BiquadType::Bandpass, deep ? 700 : 1180, 5)).connect(vg);
  vg.connect(out);
  vo.start(t);
  vo.stop(t + 14);
}

void World::bell(double fr, double t, double lvl, wa::StereoPannerNode& out, double outPan) {
  traceCall("bell", {fr, t, lvl, outPan});
  auto& car = osc(OscType::Sine, fr);
  auto& mod = osc(OscType::Sine, fr * 3.5);
  auto& mg = g(0);
  auto& bg = g(0);
  mg.gain.setValueAtTime(static_cast<float>(fr * 2.2), t);
  mg.gain.exponentialRampToValueAtTime(static_cast<float>(fr * .03), t + 4);
  mod.connect(mg).connect(car.frequency);
  bg.gain.setValueAtTime(0, t);
  bg.gain.linearRampToValueAtTime(static_cast<float>(lvl), t + .01);
  bg.gain.exponentialRampToValueAtTime(.0001f, t + 5);
  car.connect(bg).connect(out);
  car.start(t);
  mod.start(t);
  car.stop(t + 5.2);
  mod.stop(t + 5.2);
}

void World::playTerm(int i, double t) {
  const Orb& v = V_[i];
  traceCall("playTerm", {v.note, v.pan, v.bell ? 1.0 : 0.0, t});
  wa::Context::VoiceScope voice(c_);
  const double fr = mtof(v.note), x = P(kAxis);
  const double det = (dice() * 2 - 1) * P(kWind) * 6;
  auto& pan = panner(v.pan);
  if (x < .97) {
    const double am = 1 - x;
    auto& lp = f(BiquadType::Lowpass, fr * 6);
    lp.frequency.setTargetAtTime(static_cast<float>(fr * 1.5), t, 1.5);
    auto& e = g(0);
    e.gain.setValueAtTime(0, t);
    e.gain.linearRampToValueAtTime(static_cast<float>(.16 * am), t + .06);
    e.gain.setTargetAtTime(0, t + .06, 2.2);
    struct P3 { double m; OscType ty; double gv; };
    for (const P3& p : {P3{1, OscType::Sine, 1}, P3{2, OscType::Triangle, .18}, P3{3.003, OscType::Sine, .06}}) {
      auto& o = osc(p.ty, fr * p.m);
      o.detune.setValue(static_cast<float>(det));
      auto& og = g(p.gv);
      o.connect(og).connect(lp);
      o.start(t);
      o.stop(t + 11);
    }
    lp.connect(e).connect(pan);
    softVoice(fr, t, .05 * am, det, pan, v.pan, false);
  }
  if (x > .03) {
    auto& lp = f(BiquadType::Lowpass, fr * .8, 2);
    lp.frequency.setValueAtTime(static_cast<float>(fr * .8), t);
    lp.frequency.linearRampToValueAtTime(static_cast<float>(fr * 4.5), t + 1.8);
    lp.frequency.setTargetAtTime(static_cast<float>(fr * 2.2), t + 1.8, 1.5);
    auto& e = g(0);
    e.gain.setValueAtTime(0, t);
    e.gain.linearRampToValueAtTime(static_cast<float>(.075 * x), t + 1.6);
    e.gain.setValueAtTime(static_cast<float>(.075 * x), t + 3.2);
    e.gain.setTargetAtTime(0, t + 3.2, 1.6);
    auto& vib = osc(OscType::Sine, 5.2);
    auto& vg = g(0);
    vg.gain.setValueAtTime(0, t);
    vg.gain.linearRampToValueAtTime(static_cast<float>(7 + P(kWind) * 8), t + 2.5);
    vib.connect(vg);
    for (int s : {-1, 1}) {
      auto& o = osc(OscType::Sawtooth, fr);
      o.detune.setValue(static_cast<float>(det + s * (5 + P(kWind) * 12)));
      vg.connect(o.detune);
      o.connect(lp);
      o.start(t);
      o.stop(t + 12);
    }
    vib.start(t);
    vib.stop(t + 12);
    lp.connect(e).connect(pan);
    if (v.bell && dice() < .6) bell(fr * 2, t, .03 * x, pan, v.pan);
  }
}

void World::drop(double t, wa::Node* out) {
  traceCall("drop", {t, out == A_.lAir ? 1.0 : 0.0});
  wa::Context::VoiceScope voice(c_);
  auto& s = noiseSrc();
  auto& bp = f(BiquadType::Bandpass, 1800 + dice() * 4500, 8);
  auto& e = g(0);
  auto& p = c_.panner(0);
  p.pan.setValue(static_cast<float>(dice() * 2 - 1));
  e.gain.setValueAtTime(0, t);
  e.gain.linearRampToValueAtTime(static_cast<float>(.05 + dice() * .07), t + .002);
  e.gain.exponentialRampToValueAtTime(.0001f, t + .05 + dice() * .07);
  s.connect(bp).connect(e).connect(p);
  if (out) p.connect(*out);
  else p.connect(*A_.drops);
  s.start(t, dice() * 3);
  s.stop(t + .16);
}

// ---------------------------------------------------------------------------------------
// Commands: the reference's event listeners (L916-L937, L1208-L1218).
void World::command(const AltCommand& c) {
  if (c.type == ALT_CMD_SET_GUEST) {  // allowed before load: Dart sends it right after alt_load_state
    guestSeed_.assign(reinterpret_cast<const char16_t*>(c.text), static_cast<size_t>(std::clamp(c.text_len, 0, 64)));
    guestLetters_ = static_cast<uint64_t>(static_cast<uint32_t>(c.a)) | (static_cast<uint64_t>(static_cast<uint32_t>(c.b)) << 32);
    guestFromDart_ = true;
    return;
  }
  if (!built_) return;
  const auto removeGlides = [this](int key) {
    glides_.erase(std::remove_if(glides_.begin(), glides_.end(), [key](const Glide& g) { return g.key == key; }), glides_.end());
  };
  switch (c.type) {
    case ALT_CMD_PLAY:
      if ((c.a != 0) != running_) toggle();
      break;
    case ALT_CMD_SET_PARAM:
      if (c.a < 0 || c.a >= kEnvCount || c.b < 0 || c.b >= kKeyCount) break;
      S_.e[c.a].p[c.b] = c.value;
      if (c.b == kAxis && S_.env == kSolaris) sunPhase_ = phaseOf(c.value);
      removeGlides(c.b);
      apply();
      changed();
      break;
    case ALT_CMD_SET_AGE:
      S_.age = c.value;
      removeGlides(kCardKeyAge);
      apply();
      changed();
      break;
    case ALT_CMD_SET_VOLUME:
      S_.vol = c.value;
      apply();
      changed();
      break;
    case ALT_CMD_SET_AGING:
      S_.aging = c.a != 0;
      changed();
      break;
    case ALT_CMD_SET_DRIFT:
      S_.drift = c.a != 0;
      if (S_.drift) nextCard_ = elapsed_ + 60;
      changed();
      break;
    case ALT_CMD_SET_SESSION:
      S_.session = c.a;
      elapsed_ = 0;
      ended_ = false;
      changed();
      break;
    case ALT_CMD_SET_DESC:
      S_.desc = c.a;
      lo_.hold = false;
      changed();
      break;
    case ALT_CMD_SET_SEED: {
      if (c.a < 0 || c.a >= kEnvCount) break;
      std::u16string s(c.text_len, u'\0');
      for (int i = 0; i < c.text_len && i < 64; ++i) s[i] = static_cast<char16_t>(c.text[i]);
      S_.setSeed(c.a, s.data(), static_cast<int>(s.size()));
      seedHash_[c.a] = static_cast<uint32_t>(c.time);
      if (c.a == S_.env) dream();
      changed();
      break;
    }
    case ALT_CMD_PRESET: {
      const EnvDef& E = kEnvs[S_.env];
      if (c.a < 0 || c.a >= E.presetCount) break;
      const Preset& p = E.presets[c.a];
      bool cycle = false;
      for (int i = 0; i < p.count; ++i) if (p.values[i].key == kPresetCycle && p.values[i].value != 0) cycle = true;
      for (int i = 0; i < p.count; ++i) {
        const PresetValue& pv = p.values[i];
        if (pv.key == kPresetCycle) S_.e[S_.env].cycle = pv.value != 0;
        else if (pv.key == kAxis && cycle) sunPhase_ = phaseOf(pv.value);
        else glide(S_.env, pv.key, pv.value, 10);
      }
      apply();
      emit(ALT_EV_PRESET, S_.env, c.a);
      changed();
      break;
    }
    case ALT_CMD_MUTE_VOICE:
      if (c.a >= 0 && c.a < vCount_) {
        V_[c.a].muted = !V_[c.a].muted;
        if (!V_[c.a].muted) emit(ALT_EV_FLASH, S_.env, c.a);
      }
      break;
    case ALT_CMD_SWITCH_ENV:
      switchEnv(c.a);
      break;
    case ALT_CMD_POKE:
      poke();
      break;
    case ALT_CMD_SET_CYCLE:
      S_.e[S_.env].cycle = c.a != 0;
      if (S_.env == kSolaris && S_.e[kSolaris].cycle) sunPhase_ = phaseOf(P(kAxis));
      changed();
      break;
    case ALT_CMD_LOFI_HOLD:
      if (S_.env != kLofi) break;
      lo_.hold = !lo_.hold;
      emit(ALT_EV_HOLD, S_.env, lo_.hold ? 1 : 0);
      break;
    case ALT_CMD_ESCHER_FLIP:
      if (S_.env != kEscher) break;
      glide(kEscher, kAxis, 1 - P(kAxis), 8);
      emit(ALT_EV_FLIP, S_.env);
      break;
    case ALT_CMD_MUTE_RING:
      if (S_.env != kMandala || c.a < 0 || c.a >= ringCount_) break;
      rings_[c.a].muted = !rings_[c.a].muted;
      emit(ALT_EV_RING_MUTE, S_.env, c.a, rings_[c.a].muted ? 1 : 0);
      break;
    case ALT_CMD_BLOW:
      if (S_.env != kMandala || blowStart_ != 0) break;
      blowStart_ = now_;
      if (running_) whoosh();
      emit(ALT_EV_BLOW, S_.env);
      break;
    default:
      break;
  }
}

void World::fillSnapshot(AltSnapshot& s) const {
  s.state_version = stateVersion_;
  s.env = S_.env;
  s.playing = running_;
  s.ended = ended_;
  s.mode_index = modeIndex_;
  s.world_now = now_;
  s.elapsed = elapsed_;
  s.played = played_;
  s.speed = speed();
  s.vol = S_.vol;
  s.age = S_.age;
  s.aging = S_.aging;
  s.drift = S_.drift;
  s.session = S_.session;
  s.desc = S_.desc;
  s.cycle = S_.e[S_.env].cycle;
  s.orb_count = vCount_;
  for (int k = 0; k < kKeyCount && k < ALT_KEY_COUNT; ++k) s.params[k] = S_.e[S_.env].p[k];
  for (int i = 0; i < vCount_ && i < ALT_MAX_ORBS; ++i) {
    const Orb& v = V_[i];
    s.orb_pos[i] = v.pos;
    s.orb_period[i] = v.period;
    s.orb_note[i] = v.note;
    s.orb_pan[i] = v.pan;
    s.orb_bx[i] = v.bx;
    s.orb_bp[i] = v.bp;
    s.orb_sr[i] = v.sr;
    s.orb_muted[i] = v.muted;
    s.orb_bell[i] = v.bell;
  }
  s.clk = clk();
  s.attn = attn_;
  s.esc_w = esc_.w;
  s.esc_sht = esc_.shT;
  s.esc_sd = esc_.sd;
  s.esc_pc = (((57 + esc_.pcs[0]) % 12) + 12) % 12;
  s.esc_mode = ((esc_.mi % 7) + 7) % 7;
  for (int k = 0; k < 7; ++k) s.esc_pcs[k] = esc_.pcs[k];
  s.ring_count = ringCount_;
  for (int i = 0; i < ringCount_ && i < ALT_MAX_RINGS; ++i) {
    const Ring& r = rings_[i];
    s.ring_m[i] = r.M;
    s.ring_rot[i] = r.rot;
    s.ring_ang0[i] = r.ang0;
    s.ring_d[i] = r.d;
    s.ring_step_base[i] = r.stepBase;
    s.ring_muted[i] = r.muted;
  }
  s.m_revealed = mRevealed_;
  s.grow_t = growT_;
  s.blow_start = blowStart_;
  s.bam_ph[0] = bam_[0].ph;
  s.bam_ph[1] = bam_[1].ph;
  s.moss_t = mossT_;
  s.lo_bt0 = lo_.bT0;
  s.lo_bdur = lo_.bDur;
  s.lo_ba = lo_.bA;
  s.lo_hold = lo_.hold;
  s.lo_sec = running_ && lo_.hasSec ? lo_.sec.type : -1;
  s.lo_bank_ready = fixedBank_ != nullptr || (jobs_ && jobs_->bank() != nullptr);
  s.guest_word_len = static_cast<int32_t>(std::min<size_t>(guestWord_.size(), 48));
  for (int i = 0; i < s.guest_word_len; ++i) s.guest_word[i] = guestWord_[i];
}

}  // namespace alt
