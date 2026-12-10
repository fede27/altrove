// Level C fidelity: the same Web Audio graphs rendered by Chrome (tools/reference/render-chrome.mjs)
// and by the native engine must match sample by sample within each case's tolerance.
#include <cmath>
#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <fstream>
#include <map>
#include <optional>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "core/json.h"
#include "core/rng.h"
#include "test.h"
#include "wa/context.h"

using namespace alt;
using namespace alt::wa;

namespace {

std::string readFile(const std::string& p) {
  std::ifstream f(p, std::ios::binary);
  std::stringstream ss;
  ss << f.rdbuf();
  return ss.str();
}

std::shared_ptr<AudioBuffer> makeBuffer(double ctxRate, const json::Value& b) {
  Rng rand(static_cast<uint32_t>(b["seed"].num));
  const std::string kind = b["kind"].str;
  if (kind == "noise") {
    const double sr = b.find("sampleRate") ? b["sampleRate"].num : ctxRate;
    const int ch = static_cast<int>(b["channels"].num), len = static_cast<int>(std::floor(sr * b["seconds"].num));
    auto buf = AudioBuffer::make(ch, len, sr);
    for (int c = 0; c < ch; ++c) for (int i = 0; i < len; ++i) buf->data[c][i] = static_cast<float>(rand() * 2 - 1);
    return buf;
  }
  // kind == "impulse": the reference impulse() (L289) with a seeded random.
  const int len = static_cast<int>(std::floor(ctxRate * b["seconds"].num));
  auto buf = AudioBuffer::make(2, len, ctxRate);
  for (int c = 0; c < 2; ++c) {
    float* d = buf->data[c].data();
    double lp = 0, e = 0;
    const double att = ctxRate * .012;
    for (int i = 0; i < len; ++i) {
      const double t = static_cast<double>(i) / len;
      lp += ((rand() * 2 - 1) - lp) * (.45 - .33 * t);
      const double v = lp * std::pow(1 - t, 2.4) * (i < att ? i / att : 1);
      d[i] = static_cast<float>(v);
      e += v * v;
    }
    const double s = 1 / std::sqrt(e ? e : 1);
    for (int i = 0; i < len; ++i) d[i] = static_cast<float>(d[i] * s);
  }
  return buf;
}

AudioParam* paramOf(Node* n, const std::string& name) {
  switch (n->kind) {
    case Node::Kind::Oscillator: { auto* o = static_cast<OscillatorNode*>(n); return name == "frequency" ? &o->frequency : &o->detune; }
    case Node::Kind::Gain: return &static_cast<GainNode*>(n)->gain;
    case Node::Kind::Biquad: {
      auto* b = static_cast<BiquadNode*>(n);
      return name == "frequency" ? &b->frequency : name == "Q" ? &b->Q : name == "gain" ? &b->gain : &b->detune;
    }
    case Node::Kind::Panner: return &static_cast<StereoPannerNode*>(n)->pan;
    case Node::Kind::Delay: return &static_cast<DelayNode*>(n)->delayTime;
    case Node::Kind::BufferSource: { auto* s = static_cast<BufferSourceNode*>(n); return name == "playbackRate" ? &s->playbackRate : &s->detune; }
    default: return nullptr;
  }
}

struct Result { double maxAbs = 0, refRms = 0, errRms = 0; };

Result runCase(const json::Value& cs, double sr, const std::vector<float>& chrome, std::vector<std::shared_ptr<AudioBuffer>>& keep) {
  Context c(sr);
  std::map<std::string, Node*> N;
  // "voice": the graph is built as one voice of the world (VoiceScope), like a player function.
  std::optional<Context::VoiceScope> voice;
  if (const auto* v = cs.find("voice"); v && v->b) voice.emplace(c);
  for (const auto& n : cs["nodes"].arr) {
    const std::string type = n["type"].str;
    Node* node = nullptr;
    if (type == "osc") {
      const std::string w = n["wave"].str;
      auto& o = c.osc(w == "sine" ? OscType::Sine : w == "sawtooth" ? OscType::Sawtooth : w == "triangle" ? OscType::Triangle : OscType::Square,
                      static_cast<float>(n["frequency"].num));
      if (n.find("detune")) o.detune.setValue(static_cast<float>(n["detune"].num));
      node = &o;
    } else if (type == "gain") {
      node = &c.gain(static_cast<float>(n["gain"].num));
    } else if (type == "biquad") {
      const std::string f = n["filter"].str;
      auto& b = c.biquad(f == "lowpass" ? BiquadType::Lowpass : f == "highpass" ? BiquadType::Highpass : f == "bandpass" ? BiquadType::Bandpass : BiquadType::Lowshelf,
                         static_cast<float>(n["frequency"].num));
      if (n.find("Q")) b.Q.setValue(static_cast<float>(n["Q"].num));
      if (n.find("gain")) b.gain.setValue(static_cast<float>(n["gain"].num));
      node = &b;
    } else if (type == "panner") {
      node = &c.panner(static_cast<float>(n["pan"].num));
    } else if (type == "buffer") {
      keep.push_back(makeBuffer(sr, n["buffer"]));
      auto& s = c.bufferSource(keep.back().get());
      s.loop = n.find("loop") && n["loop"].b;
      if (n.find("playbackRate")) s.playbackRate.setValue(static_cast<float>(n["playbackRate"].num));
      if (n.find("detune")) s.detune.setValue(static_cast<float>(n["detune"].num));
      node = &s;
    } else if (type == "delay") {
      auto& d = c.delay(n["max"].num);
      d.delayTime.setValue(static_cast<float>(n["delayTime"].num));
      node = &d;
    } else if (type == "shaper") {
      auto& w = c.waveShaper();
      const int len = static_cast<int>(n["curve"]["n"].num);
      const double k = n["curve"]["k"].num;
      auto curve = std::make_shared<std::vector<float>>(len);
      for (int i = 0; i < len; ++i) { const double x = static_cast<double>(i) / (len - 1) * 2 - 1; (*curve)[i] = static_cast<float>(std::tanh(k * x) / k); }
      w.setCurve(*curve);
      node = &w;
    } else if (type == "conv") {
      auto& cv = c.convolver();
      keep.push_back(makeBuffer(sr, n["buffer"]));
      cv.swapKernel(ConvolverKernel::fromBuffer(*keep.back(), true));
      node = &cv;
    } else if (type == "comp") {
      auto& k = c.compressor();
      k.threshold.setValue(static_cast<float>(n["threshold"].num));
      k.ratio.setValue(static_cast<float>(n["ratio"].num));
      k.attack.setValue(static_cast<float>(n["attack"].num));
      k.release.setValue(static_cast<float>(n["release"].num));
      node = &k;
    }
    if (const auto* autos = n.find("auto")) {
      for (const auto& [pname, events] : autos->obj) {
        AudioParam* p = paramOf(node, pname);
        for (const auto& ev : events.arr) {
          const std::string op = ev[0].str;
          const float v = static_cast<float>(ev[1].num);
          if (op == "set") p->setValueAtTime(v, ev[2].num);
          else if (op == "lin") p->linearRampToValueAtTime(v, ev[2].num);
          else if (op == "exp") p->exponentialRampToValueAtTime(v, ev[2].num);
          else if (op == "target") p->setTargetAtTime(v, ev[2].num, ev[3].num);
          else if (op == "cancel") p->cancelScheduledValues(ev[1].num);
        }
      }
    }
    N[n["id"].str] = node;
  }
  N["dest"] = &c.destination();
  for (const auto& e : cs["edges"].arr) {
    const std::string to = e[1].str;
    const size_t dot = to.find('.');
    Node* from = N[e[0].str];
    if (dot == std::string::npos) from->connect(*N[to]);
    else from->connect(*paramOf(N[to.substr(0, dot)], to.substr(dot + 1)));
  }
  for (const auto& n : cs["nodes"].arr) {
    Node* node = N[n["id"].str];
    if (const auto* st = n.find("start")) {
      if (node->kind == Node::Kind::BufferSource)
        static_cast<BufferSourceNode*>(node)->start(st->num, n.find("offset") ? n["offset"].num : 0);
      else static_cast<ScheduledSource*>(node)->start(st->num);
    }
    if (const auto* sp = n.find("stop")) static_cast<ScheduledSource*>(node)->stop(sp->num);
  }
  voice.reset();

  const size_t frames = chrome.size() / 2;
  std::vector<float> L, R;
  float l[kQ], r[kQ];
  while (L.size() < frames) {
    c.render(l, r);
    L.insert(L.end(), l, l + kQ);
    R.insert(R.end(), r, r + kQ);
  }
  if (const char* dump = std::getenv("ALTROVE_DUMP_DIR")) {
    std::ofstream f(std::string(dump) + "/" + cs["name"].str + ".native.f32", std::ios::binary);
    f.write(reinterpret_cast<const char*>(L.data()), sizeof(float) * frames);
    f.write(reinterpret_cast<const char*>(R.data()), sizeof(float) * frames);
  }
  Result res;
  for (size_t i = 0; i < frames; ++i) {
    for (int ch = 0; ch < 2; ++ch) {
      const double ref = chrome[ch * frames + i], got = ch ? R[i] : L[i];
      res.maxAbs = std::max(res.maxAbs, std::fabs(ref - got));
      res.refRms += ref * ref;
      res.errRms += (ref - got) * (ref - got);
    }
  }
  res.refRms = std::sqrt(res.refRms / (2.0 * frames));
  res.errRms = std::sqrt(res.errRms / (2.0 * frames));
  return res;
}

}  // namespace

TEST(chrome_golden_webaudio_graphs) {
  const auto spec = json::parse(readFile(std::string(ALTROVE_TOOLS_DIR) + "/reference/webaudio-cases.json"));
  const double sr = spec["sampleRate"].num;
  int compared = 0;
  for (const auto& cs : spec["cases"].arr) {
    const std::string name = cs["name"].str;
    const std::string raw = readFile(std::string(ALTROVE_GOLDEN_DIR) + "/webaudio/" + name + ".f32");
    if (raw.empty()) { alttest::fail(__FILE__, __LINE__, "missing golden for " + name); continue; }
    std::vector<float> chrome(raw.size() / sizeof(float));
    std::memcpy(chrome.data(), raw.data(), raw.size());
    std::vector<std::shared_ptr<AudioBuffer>> keep;
    const Result r = runCase(cs, sr, chrome, keep);
    const double snr = 20 * std::log10((r.refRms + 1e-12) / (r.errRms + 1e-15));
    std::printf("    %-36s max|diff| %.2e  ref rms %.3f  SNR %6.1f dB\n", name.c_str(), r.maxAbs, r.refRms, snr);
    if (!(r.maxAbs <= cs["tol"].num)) alttest::fail(__FILE__, __LINE__, name + " exceeds tolerance");
    ++compared;
  }
  CHECK(compared >= 13);
}
