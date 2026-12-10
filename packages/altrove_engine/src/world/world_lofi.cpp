// Lo-fi: one clock, everything on the bar; the beat turns into breath (L589-L818).
// Harmony (chRoot, chNotes, snap, voiceLead), song form (genMotif, answer, buildLofi,
// nextSection), the bank players (pb, rh, loBass, loLead, loKick, loSnare, loHat, pop) and the
// composer (loStep, loMel, loTick). ARCHITECTURE §5.4 maps each invariant to these lines.
#include <algorithm>
#include <cmath>

#include "core/js_math.h"
#include "world/world.h"

namespace alt {

using namespace ref;
using wa::BiquadType;
using wa::OscType;

namespace {
int mod(int a, int n) { return ((a % n) + n) % n; }
int floorDiv(int a, int n) { return static_cast<int>(std::floor(static_cast<double>(a) / n)); }
int clampDeg(int v) { return std::max(-2, std::min(7, v)); }
}  // namespace

// ---------------------------------------------------------------------------------------
// harmony (L589-L595, L729-L731)
int World::chRoot(const Chord& ch) const { return 46 + mod(lo_.key + ch.deg - 46, 12); }

int World::chNotes(const Chord& ch, double d, int* out) const {
  const int r = chRoot(ch);
  const QualityDef& q = kLQ[ch.q];
  const int th = q.iv[1];
  int sv = 0;
  for (int i = 0; i < q.n; ++i) if (q.iv[i] == 10 || q.iv[i] == 11) { sv = q.iv[i]; break; }
  int n = 0;
  if (d < .55) {
    for (int i = 0; i < q.n; ++i) if (q.iv[i]) out[n++] = r + q.iv[i];
    return n;
  }
  out[n++] = r;
  out[n++] = r + 7;
  if (d < .8 && sv) out[n++] = r + sv;
  out[n++] = r + 14;
  out[n++] = r + th + 12;
  return n;
}

int World::melMidi(int deg) const {
  const int n = 5, o = floorDiv(deg, n), i = mod(deg, n);
  return lo_.melBase + o * 12 + lo_.scale[i];
}

int World::snap(int m, const Chord& ch) const {
  const int r = chRoot(ch);
  const QualityDef& q = kLQ[ch.q];
  for (int dd : {0, -1, 1, -2, 2, -3, 3}) {
    const int pc = mod(m + dd, 12);
    for (int i = 0; i < q.n; ++i) if ((r + q.iv[i]) % 12 == pc) return m + dd;
  }
  return m;
}

// smooth voice leading: the inversion closest to the previous chord, anchored around the middle
int World::voiceLead(const int* ns, int n, int* out) {
  int s[6];
  std::copy(ns, ns + n, s);
  std::stable_sort(s, s + n);
  struct Cand { int v[6]; };
  Cand C[12];
  int nc = 0;
  for (int i = 0; i < n; ++i) {
    int v[6];
    for (int j = 0; j < n; ++j) v[j] = j < i ? s[j] + 12 : s[j];
    std::stable_sort(v, v + n);
    for (int o : {-12, 0}) {
      for (int j = 0; j < n; ++j) C[nc].v[j] = v[j] + o;
      ++nc;
    }
  }
  int pool[12], np = 0;
  for (int i = 0; i < nc; ++i) if (C[i].v[0] >= 48 && C[i].v[n - 1] <= 79) pool[np++] = i;
  if (!np) for (int i = 0; i < nc; ++i) pool[np++] = i;
  const auto mean = [n](const int* v) { int a = v[0]; for (int j = 1; j < n; ++j) a += v[j]; return static_cast<double>(a) / n; };
  double pm = 62;
  if (lo_.hasPv) { int a = lo_.pv[0]; for (int j = 1; j < lo_.pvN; ++j) a += lo_.pv[j]; pm = static_cast<double>(a) / lo_.pvN; }
  int best = pool[0];
  double bd = 1e9;
  for (int k = 0; k < np; ++k) {
    const int* v = C[pool[k]].v;
    const double m = mean(v), dd = std::fabs(m - pm) * .7 + std::fabs(m - 62) * .3 + (v[n - 1] > 76 ? 2 : 0);
    if (dd < bd) { bd = dd; best = pool[k]; }
  }
  lo_.hasPv = true;
  lo_.pvN = n;
  std::copy(C[best].v, C[best].v + n, lo_.pv);
  std::copy(C[best].v, C[best].v + n, out);
  return n;
}

// ---------------------------------------------------------------------------------------
// song form (L597-L653)
namespace {
struct MotifBuilder {
  // genMotif(r, slots, n, deg0, maxDur) (L618-L623)
  template <class Motif>
  static void gen(Rng& r, const int* slots, int ns, int n, int deg0, int maxDur, const int* stable, Motif& M) {
    struct SW { int s; double w; };
    SW a[12];
    for (int i = 0; i < ns; ++i) a[i] = {slots[i], r() + (slots[i] % 8 == 0 ? .35 : 0)};
    std::stable_sort(a, a + ns, [](const SW& x, const SW& y) { return y.w - x.w < 0; });
    int pk[12];
    const int cnt = std::min(n, ns);
    for (int i = 0; i < cnt; ++i) pk[i] = a[i].s;
    std::stable_sort(pk, pk + cnt);
    int deg = deg0;
    static constexpr int steps[7] = {-2, -1, -1, 1, 1, 2, 0};
    M.len = cnt;
    for (int i = 0; i < cnt; ++i) {
      if (i) deg = clampDeg(deg + steps[static_cast<int>(std::floor(r() * 7))]);
      M.n[i].s = pk[i];
      M.n[i].deg = deg;
      M.n[i].imp = r() - (i == 0 ? 2 : 0) - (pk[i] % 16 == 0 ? .5 : 0);
    }
    auto& L = M.n[cnt - 1];
    const int oc = floorDiv(L.deg, 5) * 5;
    int cand[3] = {oc + stable[0], oc + stable[1], oc + stable[2]};
    const int target = L.deg;
    std::stable_sort(cand, cand + 3, [target](int x, int y) { return std::abs(x - target) - std::abs(y - target) < 0; });
    L.deg = cand[0];
    for (int i = 0; i < cnt; ++i) {
      const int nx = i < cnt - 1 ? M.n[i + 1].s : 32;
      M.n[i].dur = std::max(1, std::min(maxDur, nx - M.n[i].s));
    }
    int idx[12];
    for (int i = 0; i < cnt; ++i) idx[i] = i;
    std::stable_sort(idx, idx + cnt, [&M](int x, int y) { return M.n[x].imp - M.n[y].imp < 0; });
    for (int i = 0; i < cnt; ++i) M.n[idx[i]].rank = i;
  }

  // answer(M, r) (L625-L626): same rhythm, one inner note moved, a different landing note.
  template <class Motif>
  static void answer(const Motif& M, Rng& r, const int* stable, Motif& V) {
    V = M;
    if (V.len > 2) {
      const int i = 1 + static_cast<int>(std::floor(r() * (V.len - 2)));
      const int sgn = r() < .5 ? -1 : 1;
      V.n[i].deg = clampDeg(V.n[i].deg + sgn * (1 + static_cast<int>(std::floor(r() * 2))));
    }
    auto& L = V.n[V.len - 1];
    const int oc = floorDiv(L.deg, 5) * 5, cur = mod(L.deg - oc, 5);
    L.deg = oc + (cur == stable[0] ? stable[1] : stable[0]);
  }
};
}  // namespace

void World::buildLofi(Rng& r) {
  const Mode& md = mode();
  Lo& lo = lo_;
  lo.key = md.root;
  lo.minor = md.minor;
  static constexpr int majS[5] = {0, 2, 4, 7, 9}, minS[5] = {0, 3, 5, 7, 10};
  static constexpr int majSt[3] = {0, 2, 3}, minSt[3] = {0, 1, 3};
  std::copy(md.minor ? minS : majS, (md.minor ? minS : majS) + 5, lo.scale);
  std::copy(md.minor ? minSt : majSt, (md.minor ? minSt : majSt) + 3, lo.stable);
  lo.melBase = 57 + mod(lo.key - 57, 12);
  lo.tonic = md.minor ? Chord{0, kQM9} : Chord{0, kQMaj9};
  const int poolN = md.minor ? 5 : 6;
  const Chord(*pool)[4] = md.minor ? kPMin : kPMaj;
  int others[6], no = 0;
  for (int i = 0; i < poolN; ++i) if (i != md.pi) others[no++] = i;
  const int pref0 = md.minor ? 2 : 4, pref1 = md.minor ? 4 : 5;
  const int bi = others[static_cast<int>(std::floor(r() * no))];
  int rest[6], nr = 0;
  for (int i = 0; i < no; ++i) if (others[i] != bi) rest[nr++] = others[i];
  int cpref[6], ncp = 0;
  for (int i = 0; i < nr; ++i) if (rest[i] == pref0 || rest[i] == pref1) cpref[ncp++] = rest[i];
  int ci;
  if (ncp && r() < .65) ci = cpref[static_cast<int>(std::floor(r() * ncp))];
  else ci = rest[static_cast<int>(std::floor(r() * nr))];
  lo.progs[0] = pool[md.pi];
  lo.progs[1] = pool[bi];
  lo.progs[2] = pool[ci];
  for (int k = 0; k < 3; ++k) {
    lo.simple[k][0] = lo.tonic;
    Chord second{5, md.minor ? kQM9 : kQMaj9};
    for (int i = 0; i < 4; ++i) {
      const Chord& c = lo.progs[k][i];
      if (c.deg != 0 && c.q != kQD13) { second = c; break; }
    }
    lo.simple[k][1] = second;
  }
  static constexpr int slotsA[12] = {0, 3, 6, 8, 10, 14, 16, 19, 22, 24, 27, 30};
  static constexpr int slotsB[11] = {2, 4, 7, 8, 12, 15, 18, 20, 23, 26, 28};
  static constexpr int slotsC[4] = {0, 8, 16, 24};
  {
    const int n = 6 + static_cast<int>(std::floor(r() * 3)), d0 = 2 + static_cast<int>(std::floor(r() * 3));
    MotifBuilder::gen(r, slotsA, 12, n, d0, 6, lo.stable, lo.mot[kMelA]);
  }
  {
    const int n = 5 + static_cast<int>(std::floor(r() * 3)), d0 = 4 + static_cast<int>(std::floor(r() * 3));
    MotifBuilder::gen(r, slotsB, 11, n, d0, 6, lo.stable, lo.mot[kMelB]);
  }
  {
    const int n = 3 + static_cast<int>(std::floor(r() * 2)), d0 = 1 + static_cast<int>(std::floor(r() * 3));
    MotifBuilder::gen(r, slotsC, 4, n, d0, 8, lo.stable, lo.mot[kMelC]);
  }
  // lo.mot = {A, A2: answer(A, r), B, B2: answer(B, r), C}
  MotifBuilder::answer(lo.mot[kMelA], r, lo.stable, lo.mot[kMelA2]);
  MotifBuilder::answer(lo.mot[kMelB], r, lo.stable, lo.mot[kMelB2]);
  lo.dB = r() < .5 ? kDpB : kDpB2;
  lo.hrB = r() < .5 ? 1 : 2;
  lo.srng = Rng(toUint32(std::floor(r() * 4294967296.0)));
  lo.hasSec = false;
  lo.hasChord = false;
  lo.kind = -1;
  lo.hasPv = false;
}

void World::loMutate() {
  Motif& M = lo_.mot[kMelA];
  if (!M.len) return;
  Note& n = M.n[static_cast<int>(std::floor(dice() * M.len))];
  n.deg = clampDeg(n.deg + (dice() < .5 ? -1 : 1));
}

void World::nextSection(double t, double d, double sd) {
  traceCall("nextSection", {t, d, sd});
  Lo& lo = lo_;
  const bool deep = d >= .35;
  const bool hasPrev = lo.hasSec;
  const Section prev = lo.sec;
  int type = hasPrev ? prev.nx : (deep ? kSecA2 : kSecIntro);
  const auto core = [](int s) { return s == kSecA2 || s == kSecB || s == kSecC; };
  if (deep && !core(type)) type = kSecA2;
  const SecDef& Z = kSecs[type];
  const int len = Z.len[static_cast<int>(std::floor(lo.srng() * Z.lenCount))];
  Transition opts[5];
  int no = 0;
  for (int i = 0; i < kTR[type].n; ++i) if (!deep || core(kTR[type].t[i].sec)) opts[no++] = kTR[type].t[i];
  if (!no) opts[no++] = {kSecA2, 1};
  double sum = 0;
  for (int i = 0; i < no; ++i) sum += opts[i].w;
  double u = lo.srng() * sum;
  int nx = opts[0].sec;
  for (int i = 0; i < no; ++i) {
    u -= opts[i].w;
    if (u <= 0) { nx = opts[i].sec; break; }
  }
  lo.sec = {type, lo.bar, len, nx, Z.pg >= 0 ? Z.pg : (hasPrev && prev.pg >= 0 ? prev.pg : 0)};
  lo.hasSec = true;
  if (Z.pg >= 0) lo.reset = true;
  else lo.force = true;
  lo.mStep = 0;
  lo.fill = 0;
  auto& q = A_.secLp->frequency;
  q.cancelScheduledValues(t);
  if (Z.filt == 1 && !deep) { q.setValueAtTime(650, t); q.exponentialRampToValueAtTime(18000, t + len * 16 * sd); }
  else if (Z.filt == 2 && !deep) q.setTargetAtTime(950, t, .03);
  else q.setTargetAtTime(18000, t, .04);
}

// ---------------------------------------------------------------------------------------
// players (L713-L734)
const LofiBank* World::bank() {
  if (fixedBank_) return fixedBank_;
  return jobs_ ? jobs_->bank() : nullptr;
}

wa::StereoPannerNode& World::lPan(double v, wa::Node& out) {
  auto& p = c_.panner(static_cast<float>(v));
  p.connect(out);
  return p;
}

World::Played World::pb(const wa::AudioBuffer* buf, double t, double rate, double gain, wa::Node& out, double att, double end, double rel) {
  auto& s = c_.bufferSource(buf);
  auto& gg = g(0);
  s.playbackRate.setValue(static_cast<float>(rate));
  if (att > .004) { gg.gain.setValueAtTime(0, t); gg.gain.linearRampToValueAtTime(static_cast<float>(gain), t + att); }
  else gg.gain.setValueAtTime(static_cast<float>(gain), t);
  double stop = t + buf->duration() / rate;
  if (end != 0) {
    const double te = t + std::max(end, att + .02);
    gg.gain.setTargetAtTime(0, te, rel);
    stop = std::min(stop, te + rel * 7);
  }
  s.connect(gg).connect(out);
  s.start(t);
  s.stop(stop + .02);
  return {&s, stop};
}

namespace {
const LofiBank::Entry& pickEntry(const std::vector<LofiBank::Entry>& set, int m, double& rate) {
  const LofiBank::Entry* e = &set[0];
  for (const auto& o : set) if (std::abs(o.m - m) < std::abs(e->m - m)) e = &o;
  rate = std::pow(2, (m - e->m) / 12.0);
  return *e;
}
}  // namespace

void World::rh(int m, double t, double dur, double vel, double att, double amp) {
  traceCall("rh", {static_cast<double>(m), t, dur, vel, att, amp});
  const LofiBank* B = bank();
  if (!B) return;
  wa::Context::VoiceScope voice(c_);
  const bool hard = vel > .6;
  double rate;
  const auto& e = pickEntry(hard ? B->rhH : B->rhS, m, rate);
  pb(e.b.get(), t, rate, .12 * amp * vel / (hard ? .85 : .38), *A_.lRh, att, dur, .12 + att * .3);
}

void World::loBass(int m, double t, double dur, double v, double att) {
  traceCall("loBass", {static_cast<double>(m), t, dur, v, att});
  const LofiBank* B = bank();
  if (!B) return;
  wa::Context::VoiceScope voice(c_);
  double rate;
  const auto& e = pickEntry(B->bs, m, rate);
  pb(e.b.get(), t, rate, v * 1.35, *A_.lBs, att, dur, .07 + att * .3);
}

void World::loLead(int m, double t, double dur, double v, double att, double pan) {
  traceCall("loLead", {static_cast<double>(m), t, dur, v, att, pan});
  const LofiBank* B = bank();
  if (!B) return;
  wa::Context::VoiceScope voice(c_);
  double rate;
  const auto& e = pickEntry(B->gt, m, rate);
  const Played o = pb(e.b.get(), t, rate, v * 1.25, lPan(pan, *A_.lMus), att, dur, .18 + att * .4);
  auto& lfo = osc(OscType::Sine, 440);
  auto& lg = g(0);
  lfo.frequency.setValue(static_cast<float>(4.8 + dice() * .6));
  lg.gain.setValueAtTime(0, t);
  lg.gain.linearRampToValueAtTime(0, t + .25 + att);
  lg.gain.linearRampToValueAtTime(10, t + .9 + att);
  lfo.connect(lg).connect(o.s->detune);
  lfo.start(t);
  lfo.stop(o.stop + .05);
}

void World::loKick(double t, double v, double soft) {
  traceCall("loKick", {t, v, soft});
  const LofiBank* B = bank();
  if (!B) return;
  wa::Context::VoiceScope voice(c_);
  auto& lp = f(BiquadType::Lowpass, 9000 - 8300 * soft, .6);
  lp.connect(*A_.lDrum);
  pb(B->kick.get(), t, 1 - .06 * soft, v, lp, .002 + .03 * soft, 0, 0);
}

void World::loSnare(double t, double v, double m) {
  traceCall("loSnare", {t, v, m});
  const LofiBank* B = bank();
  if (!B) return;
  wa::Context::VoiceScope voice(c_);
  auto& out = lPan(.08, *A_.lDrum);
  const double wS = 1 - sm(0, .5, m), wR = sm(0, .35, m) * (1 - sm(.55, .9, m)) * .8, wB = sm(.4, .9, m) * .9;
  if (wS > .01) pb(B->snare.get(), t, 1, v * wS, out, 0, 0, 0);
  if (wR > .01) pb(B->rim.get(), t, 1, v * wR, out, 0, 0, 0);
  if (wB > .01) pb(B->brush.get(), t - .03 * m, 1, v * wB, out, .01, 0, 0);
}

void World::loHat(double t, double v) {
  traceCall("loHat", {t, v});
  const LofiBank* B = bank();
  if (!B) return;
  wa::Context::VoiceScope voice(c_);
  const wa::AudioBuffer* h = B->hats[static_cast<int>(std::floor(dice() * 3))].get();
  const double rate = .97 + dice() * .06;
  pb(h, t, rate, v * 1.3, lPan(.25, *A_.lDrum), 0, 0, 0);
}

void World::pop(double t, double v) {
  traceCall("pop", {t, v});
  wa::Context::VoiceScope voice(c_);
  auto& s = noiseSrc();
  const double fq = 1200 + dice() * 5000, q = 1.5 + dice() * 4;
  auto& bp = f(BiquadType::Bandpass, fq, q);
  auto& e = g(0);
  auto& p = lPan(dice() * 1.6 - .8, *A_.lAir);
  e.gain.setValueAtTime(0, t);
  e.gain.linearRampToValueAtTime(static_cast<float>(v), t + .0006);
  e.gain.exponentialRampToValueAtTime(.0001f, t + .004 + dice() * .015);
  s.connect(bp).connect(e).connect(p);
  s.start(t, dice() * 3);
  s.stop(t + .04);
}

// ---------------------------------------------------------------------------------------
// the composer (L617, L735-L818)
double World::hatV(int h, int s) {
  switch (h) {
    case kHat8: return s % 2 ? (dice() < .08 ? .35 : 0) : s % 4 ? .65 : 1;
    case kHat16: return s % 4 ? (s % 2 ? .35 : .6) : 1;
    case kHatOff: return s % 4 == 2 ? .95 : s % 4 == 0 ? .5 : 0;
    case kHat4: return s % 4 ? 0 : .8;
    case kHat8s: return s % 2 ? 0 : .45;
  }
  return 0;
}

void World::loStep() {
  Lo& lo = lo_;
  const EnvState& p = S_.e[kLofi];
  const double d = p.p[kAxis], t = lo.next;
  const int s = lo.step;
  const double sd = 60 / (76 - 28 * d) / 4;
  const double sw = s % 2 ? sd * (.06 + .5 * p.p[kSwing]) * (1 - sm(.4, .8, d)) : 0;
  const auto hu = [this]() { return (dice() - .5) * .008; };
  bool newCh = false;
  int ns[6];
  int nn = 0;
  if (s == 0) {
    if (!lo.hasSec || lo.bar - lo.sec.st >= lo.sec.len) nextSection(t, d, sd);
    const Section& sec = lo.sec;
    const SecDef& Z = kSecs[sec.type];
    const int sb = lo.bar - sec.st, pg = sec.pg;
    if (sb == sec.len - 1 && d < .35 && Z.dr >= 0 && Z.dr != kDpH) {
      const double u = dice();
      lo.fill = sec.nx == kSecBrk ? (u < .5 ? 1 : 0) : u < .22 ? 2 : u < .5 ? 1 : u < .68 ? 3 : 0;
    } else {
      lo.fill = 0;
    }
    const int kind = d < .45 ? 0 : d < .8 ? 1 : 2;
    const int secHr = sec.type == kSecB ? lo.hrB : sec.type == kSecC ? 2 : 1;
    const int hr = std::max(secHr, d < .35 ? 1 : d < .8 ? 2 : d < .92 ? 4 : 8);
    const Chord* list = kind == 0 ? lo.progs[pg] : kind == 1 ? lo.simple[pg] : &lo.tonic;
    const int listN = kind == 0 ? 4 : kind == 1 ? 2 : 1;
    if (kind != lo.kind || !lo.hasChord || lo.reset) { lo.kind = kind; lo.ci = 0; lo.cStart = lo.bar; newCh = true; }
    else if (lo.bar - lo.cStart >= hr) { lo.ci = (lo.ci + 1) % listN; lo.cStart = lo.bar; newCh = true; }
    else if (lo.force) newCh = true;
    lo.reset = lo.force = false;
    lo.ci %= listN;
    lo.chord = list[lo.ci];
    lo.hasChord = true;
    lo.hr = hr;
    lo.nextRoot = lo.bar - lo.cStart >= hr - 1 ? chRoot(list[(lo.ci + 1) % listN]) : chRoot(lo.chord);
    int raw[6];
    const int nr = chNotes(lo.chord, d, raw);
    if (d < .55) nn = voiceLead(raw, nr, ns);
    else { lo.hasPv = false; std::copy(raw, raw + nr, ns); nn = nr; }
    const int top = nn - 1;
    const bool soft = Z.cp < 0 && d < .35;
    if (newCh) {
      const double att = d < .55 ? .003 + .35 * sm(.3, .55, d) + (soft ? .04 : 0) : .06 + 1.4 * sm(.55, 1, d);
      const double spread = .008 + .35 * sm(.45, 1, d) + (soft ? .03 : 0);
      const double dur = d < .55 ? hr * 16 * sd - sd : 16 * sd * 1.25, vel = (.8 - .42 * d) * (soft ? .75 : 1);
      for (int i = 0; i < nn; ++i) {
        const double tt = t + i * spread + dice() * .012;
        const double vv = vel * (.86 + .14 * dice()) * (i == top ? 1.08 : 1);
        rh(ns[i], tt, dur, vv, att, 1 + 1.6 * sm(.45, 1, d));
      }
      emitAt(t, ALT_EV_LOFI, 1, 0, 1);
    } else if (d >= .35 || Z.cp == kCompC || soft) {
      const double att = .02 + 1.2 * sm(.55, 1, d), spread = .05 + .45 * sm(.45, 1, d), vel = .44 - .16 * d;
      for (int i = 0; i < nn; ++i) {
        if (dice() < .88) {
          const double tt = t + i * spread + dice() * .03;
          const double vv = vel * (.85 + .15 * dice());
          rh(ns[i], tt, 16 * sd * 1.25, vv, att, 1 + 1.6 * sm(.45, 1, d));
        }
      }
      emitAt(t, ALT_EV_LOFI, 1, 0, .5);
    }
    if (lo.bar % 2 == 0) {
      const double bA = sm(.45, .85, d), T2 = 32 * sd, lowG = 1 - .5 * bA, h = t + T2 * .45, e = t + T2;
      auto& gm = A_.lMus->gain;
      gm.setValueAtTime(static_cast<float>(lowG), t);
      if (bA > 0) { gm.linearRampToValueAtTime(1, h); gm.linearRampToValueAtTime(static_cast<float>(lowG), e); }
      auto& sg = A_.lSubG->gain;
      const double pk = .13 * bA;
      sg.setValueAtTime(static_cast<float>(pk * .15), t);
      sg.linearRampToValueAtTime(static_cast<float>(pk), h);
      sg.linearRampToValueAtTime(static_cast<float>(pk * .15), e);
      auto& ng = A_.lBreathN->gain;
      const double np = .045 * bA;
      ng.setValueAtTime(static_cast<float>(np * .1), t);
      ng.linearRampToValueAtTime(static_cast<float>(np), h);
      ng.linearRampToValueAtTime(static_cast<float>(np * .1), e);
      auto& nf = A_.lBreathF->frequency;
      nf.setValueAtTime(250, t);
      nf.linearRampToValueAtTime(700, h);
      nf.linearRampToValueAtTime(250, e);
      lo.bT0 = t;
      lo.bDur = T2;
      lo.bA = bA;
    }
    lo.bar++;
  }
  const Section& sec = lo.sec;
  const SecDef& Z = kSecs[sec.type];
  const int dk = Z.dr == kDpB ? lo.dB : Z.dr;
  const DrumPattern* P2 = dk >= 0 ? &kDP[dk] : nullptr;
  const bool stop = lo.fill == 2 && s >= 12;
  // drums: the section's groove; with depth hats leave first, snare softens into a brush, kick
  // shrinks to a heartbeat on the one
  const double hatL = 1 - sm(.04, .24, d), kx = 1 - sm(.18, .34, d), k1 = 1 - sm(.55, .7, d), soft = sm(.12, .55, d);
  const double snL = 1 - sm(.32, .52, d), mm = sm(.08, .42, d);
  // the chord tones the ghost groove and the comping use: lo.pv || chNotes(lo.chord, d)
  const auto chordTones = [&](int* out) {
    if (lo.hasPv) { std::copy(lo.pv, lo.pv + lo.pvN, out); return lo.pvN; }
    return chNotes(lo.chord, d, out);
  };
  if (P2 && !stop) {
    const double hv = hatV(P2->hat, s);
    if (hatL > .01 && hv > 0) {
      const double tt = t + sw + hu();
      loHat(tt, .07 * hatL * hv * (.75 + .25 * dice()));
      emitAt(t, ALT_EV_LOFI, 2, 0, 1);
    }
    for (int i = 0; i < P2->kn; ++i) {
      if (P2->k[i].step != s) continue;
      const double v = P2->k[i].v;
      if (s == 0) {
        if (k1 > .01) { loKick(t + hu(), .45 * k1 * (1 - .3 * soft), soft); emitAt(t, ALT_EV_LOFI, 0, 0, k1); }
      } else if (kx > .01 && dice() < .94) {
        const double tt = t + sw + hu();
        loKick(tt, .45 * v * kx * (.9 + .1 * dice()), soft);
        emitAt(t, ALT_EV_LOFI, 0, 0, kx * .6);
      }
    }
    for (int i = 0; i < P2->sn; ++i) {
      if (P2->s[i].step == s && snL > .01) {
        const double tt = t + .007 + hu() + .012 * mm;
        loSnare(tt, .26 * P2->s[i].v * snL * (.9 + .1 * dice()), mm);
      }
    }
    for (int i = 0; i < P2->gn; ++i)
      if (P2->g[i].step == s && snL > .3 && dice() < .7) loSnare(t + sw + hu(), .26 * P2->g[i].v * snL, mm);
    if (lo.fill == 1 && s >= 13 && snL > .01) {
      static constexpr double roll[3] = {.3, .45, .62};
      loSnare(t + sw + hu(), .26 * snL * roll[s - 13], mm);
    }
    if (lo.fill == 3 && (s == 13 || s == 15) && kx > .01) loKick(t + sw + hu(), .45 * (s == 13 ? .45 : .6) * kx, soft);
    // ghost groove: when the snare is gone, the chords remember its accents for a while
    const double gg = sm(.3, .45, d) * (1 - sm(.55, .7, d));
    if (gg > .01 && lo.hasChord) {
      for (int i = 0; i < P2->sn; ++i) {
        if (P2->s[i].step != s) continue;
        int tones[6];
        const int n = chordTones(tones);
        const int from = std::max(0, n - 2);
        for (int j = from; j < n; ++j) rh(tones[j], t + .008 + (j - from) * .012, sd * 2, .36, .012, gg * .9);
      }
    }
  } else if (!P2 && d >= .35 && s == 0 && k1 > .01) {
    loKick(t + hu(), .45 * k1 * (1 - .3 * soft), soft);
    emitAt(t, ALT_EV_LOFI, 0, 0, k1);
  }
  // Rhodes comping: each section answers the downbeat in its own place
  if (Z.cp >= 0 && d < .3 && lo.hasChord && !stop) {
    const CompPattern& cp = kCOMP[Z.cp];
    for (int i = 0; i < cp.n; ++i) {
      if (cp.h[i].step == s && dice() < cp.h[i].v * (1 - d / .3) * 1.6) {
        int tones[6];
        const int n = chordTones(tones);
        for (int j = 0; j < n; ++j) {
          const double tt = t + sw + j * .009 + dice() * .008;
          rh(tones[j], tt, (Z.cp == kCompH ? 6 : 3) * sd, .48 + .12 * dice(), .003, .75);
        }
      }
    }
  }
  // bass: the section's line -> long notes -> roots only -> becomes the breathing sub
  const double bL = 1 - sm(.85, .97, d);
  const int bs = Z.bs >= 0 ? Z.bs : (d >= .35 ? 2 : -1);
  if (bL > .01 && lo.hasChord && bs >= 0 && !stop) {
    const int br = chRoot(lo.chord) - 12, nr = lo.nextRoot - 12;
    const double v = .2 * bL, att = .008 + .25 * sm(.4, .9, d);
    if (d < .3) {
      if (bs == 0) {
        if (s == 0) loBass(br, t, 5 * sd, v, att);
        else if (s == 7 && kx > .3) loBass(br, t + sw, 2 * sd, v * .75, att);
        else if (s == 10) loBass(br + (dice() < .5 ? 7 : 12), t, 3 * sd, v * .8, att);
      } else if (bs == 1) {
        if (s == 0) loBass(br, t, 3 * sd, v, att);
        else if (s == 3) loBass(br, t + sw, 2 * sd, v * .55, att);
        else if (s == 6) loBass(br + 7, t, 2 * sd, v * .8, att);
        else if (s == 8) loBass(br + 12, t, 2 * sd, v * .7, att);
        else if (s == 10) loBass(br, t, 3 * sd, v * .85, att);
        else if (s == 14) loBass(nr != br ? nr - 1 : br - 5, t, 2 * sd, v * .7, att);
      } else {
        if (s == 0) loBass(br, t, 14 * sd, v, att);
        else if (s == 8 && dice() < .35) loBass(br + 7, t, 6 * sd, v * .6, att);
      }
    } else if (d < .6) {
      if (s == 0) loBass(br, t, (d < .45 ? 7 : 15) * sd, v, att);
      else if (s == 8 && d < .45) loBass(br + 7, t, 7 * sd, v * .7, att);
    } else if (s == 0) {
      loBass(br, t, 16 * sd * .95, v * (newCh ? 1 : .8), att);
    }
  }
  loMel(t + (s % 2 ? sw : 0), sd, d);
  lo.step = (s + 1) % 16;
  lo.next += sd;
}

void World::loMel(double t, double sd, double d) {
  Lo& lo = lo_;
  const Section& sec = lo.sec;
  const SecDef& Z = kSecs[sec.type];
  if (lo.mStep == 0) {
    lo.aug = d < .3 ? 1 : d < .6 ? 2 : 4;
    const int pi = static_cast<int>(std::floor(static_cast<double>(lo.bar - 1 - sec.st) / (2 * lo.aug)));
    const int idx = pi % Z.melCount;
    int it = idx >= 0 ? Z.mel[idx] : -1;  // -1: undefined (never happens in practice)
    if (d >= .5) {
      const int main = sec.type == kSecB ? kMelB : sec.type == kSecC ? kMelC : kMelA;
      it = pi % 2 ? kMelRest : main;
    }
    if (it != kMelRest && dice() < .45 * sm(.5, 1, d)) it = kMelRest;
    lo.cur = it == kMelRest || it < 0 ? -1 : it;
    if (lo.cur >= 0 && dice() < (1 - d) * .25) {
      Motif& M = lo.mot[lo.cur];
      const int i = 1 + static_cast<int>(std::floor(dice() * std::max(1, M.len - 2)));
      if (i < M.len) M.n[i].deg = clampDeg(M.n[i].deg + (dice() < .5 ? -1 : 1));
    }
  }
  const double melL = 1 - .7 * sm(.8, .95, d);
  if (lo.cur >= 0 && lo.mStep % lo.aug == 0) {
    const Motif& M = lo.mot[lo.cur];
    const int k = lo.mStep / lo.aug, N = M.len;
    const int keep = std::max(1, static_cast<int>(jsRound(N - (N - 1) * sm(.15, .8, d))));
    for (int j = 0; j < N; ++j) {
      const Note& n = M.n[j];
      if (n.s != k || n.rank >= keep) continue;
      int m = melMidi(n.deg);
      if (d > .5 && m > 66) m -= 12;
      if (d > .4 && lo.hasChord) m = snap(m, lo.chord);
      const double cap = 84 - 12 * d;
      while (m > cap) m -= 12;
      const double att = .006 + .6 * std::pow(sm(.3, .95, d), 1.3), dur = std::max(n.dur * lo.aug * sd * .92, att + .1);
      loLead(m, t, dur, .14 * (1 - .45 * d) * melL * (.85 + .15 * dice()), att, .15);
    }
  }
  lo.mStep++;
  if (lo.mStep >= 32 * lo.aug) lo.mStep = 0;
}

void World::loTick(double dt) {
  Lo& lo = lo_;
  EnvState& p = S_.e[kLofi];
  bool axisGlide = false;
  for (const Glide& gl : glides_) if (gl.key == kAxis && gl.env == kLofi) axisGlide = true;
  if (running_ && S_.desc && !lo.hold && p.p[kAxis] < .98 && !axisGlide) {
    p.p[kAxis] = std::min(.98, p.p[kAxis] + dt / (S_.desc * 60.0));
    applyAcc_ += dt;
    changed();
  }
  const double d = p.p[kAxis];
  stAcc_ += dt;
  if (stAcc_ > 1) stAcc_ = 0;
  if (!running_ || !built_) return;
  const bool building = bank() == nullptr;
  const double now = c_.currentTime();
  if (lo.next < now + .02 || lo.next > now + 2) {
    lo.next = now + .1;
    lo.step = 0;
    lo.mStep = 0;
    lo.hasSec = false;
    lo.hasChord = false;
  }
  while (lo.next < now + (building ? .75 : .3)) loStep();
  // hi-hat energy becomes vinyl crackle, crackle gives way to rain
  const double boost = sm(0, .2, d) * (1 - sm(.4, .65, d)), rate = p.p[kVinyl] * (2 + 10 * boost) * (1 - .8 * sm(.55, .9, d));
  double k = rate * dt;
  int n = static_cast<int>(std::floor(k)) + (dice() < std::fmod(k, 1.0) ? 1 : 0);
  for (int i = 0; i < n; ++i) {
    const double t = now + .05 + dice() * .1;
    pop(t, (.02 + dice() * .05) * std::sqrt(p.p[kVinyl]));
  }
  const double rE = p.p[kRain] * (.35 + .65 * sm(.15, .6, d));
  k = rE * rE * dt * 12;
  n = static_cast<int>(std::floor(k)) + (dice() < std::fmod(k, 1.0) ? 1 : 0);
  for (int i = 0; i < n; ++i) drop(now + .05 + dice() * .1, A_.lAir);
}

}  // namespace alt
