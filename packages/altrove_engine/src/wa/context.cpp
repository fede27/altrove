#include "context.h"

#include <algorithm>
#include <cassert>
#include <cmath>
#include <limits>

#ifdef ALTROVE_PROFILE
#include <chrono>
namespace alt::wa { double gProfile[16]; long long gProfileCount[16]; }
#define PROF_BEGIN(n) const auto _p0 = std::chrono::steady_clock::now();
#define PROF_END(n) gProfile[static_cast<int>((n)->kind)] += std::chrono::duration<double>(std::chrono::steady_clock::now() - _p0).count(); ++gProfileCount[static_cast<int>((n)->kind)];
#else
#define PROF_BEGIN(n)
#define PROF_END(n)
#endif

namespace alt::wa {

namespace {
constexpr float kFMax = std::numeric_limits<float>::max();
constexpr float kDetuneMax = 153600.0f;  // 1200 * log2(FLT_MAX)

Node* paramOwner(const Node::Edge& e) {
  return e.node ? e.node : static_cast<Node*>(e.param->owner);
}
}  // namespace

Context::Context(double sampleRate, PoolSizes sizes) : sr_(sampleRate), voiceTail_(static_cast<int64_t>(0.1 * sampleRate)) {
  for (int t = 0; t < 4; ++t) waves_[t] = std::make_unique<PeriodicWave>(static_cast<float>(sr_), static_cast<OscType>(t));

  auto fill = [this](auto& pool, int count) {
    using T = typename std::remove_reference_t<decltype(*pool.items[0])>;
    pool.items.reserve(count);
    pool.free.reserve(count);
    for (int i = 0; i < count; ++i) {
      auto n = std::make_unique<T>();
      n->ctx = this;
      pool.free.push_back(n.get());
      pool.items.push_back(std::move(n));
    }
  };
  gains_.items.reserve(1);
  fill(gains_, sizes.gains);
  fill(biquads_, sizes.biquads);
  fill(oscs_, sizes.oscillators);
  fill(panners_, sizes.panners);
  fill(sources_, sizes.bufferSources);
  for (auto* n : oscs_.free) n->setType(OscType::Sine);
  // Free lists are popped from the back: reverse so the first allocation is items[0].
  std::reverse(gains_.free.begin(), gains_.free.end());
  std::reverse(biquads_.free.begin(), biquads_.free.end());
  std::reverse(oscs_.free.begin(), oscs_.free.end());
  std::reverse(panners_.free.begin(), panners_.free.end());
  std::reverse(sources_.free.begin(), sources_.free.end());

  voiceStore_.reserve(sizes.voices);
  freeVoices_.reserve(sizes.voices);
  active_.reserve(sizes.voices);
  for (int i = 0; i < sizes.voices; ++i) {
    voiceStore_.push_back(std::make_unique<Voice>());
    freeVoices_.push_back(voiceStore_.back().get());
  }
  std::reverse(freeVoices_.begin(), freeVoices_.end());

  for (Node* d : std::initializer_list<Node*>{&dummyGain_, &dummyBiquad_, &dummyOsc_, &dummyPanner_, &dummySource_}) d->ctx = this;
  initParams(dummyGain_);
  initParams(dummyBiquad_);
  initParams(dummyOsc_);
  dummyOsc_.setType(OscType::Sine);
  initParams(dummyPanner_);
  initParams(dummySource_);

  auto dest = std::make_unique<DestinationNode>();
  dest->ctx = this;
  destination_ = dest.get();
  static_.push_back(std::move(dest));
}

Context::~Context() = default;

// --- params -------------------------------------------------------------------------------
void Context::initParams(GainNode& n) {
  n.gain.init(&time_, sr_, 1);
  n.gain.owner = &n;
}
void Context::initParams(BiquadNode& n) {
  const float nyq = static_cast<float>(sr_ / 2);
  n.frequency.init(&time_, sr_, 350, 0, nyq);
  n.Q.init(&time_, sr_, 1);
  n.gain.init(&time_, sr_, 0, -kFMax, 1541);
  n.detune.init(&time_, sr_, 0, -kDetuneMax, kDetuneMax);
  for (AudioParam* p : {&n.frequency, &n.Q, &n.gain, &n.detune}) p->owner = &n;
}
void Context::initParams(OscillatorNode& n) {
  const float nyq = static_cast<float>(sr_ / 2);
  n.frequency.init(&time_, sr_, 440, -nyq, nyq);
  n.detune.init(&time_, sr_, 0, -kDetuneMax, kDetuneMax);
  n.frequency.owner = n.detune.owner = &n;
}
void Context::initParams(StereoPannerNode& n) {
  n.pan.init(&time_, sr_, 0, -1, 1);
  n.pan.owner = &n;
}
void Context::initParams(BufferSourceNode& n) {
  n.playbackRate.init(&time_, sr_, 1, -kFMax, kFMax, AudioParam::Rate::K);
  n.detune.init(&time_, sr_, 0, -kFMax, kFMax, AudioParam::Rate::K);
  n.playbackRate.owner = n.detune.owner = &n;
}

// --- allocation ---------------------------------------------------------------------------
template <class T> T* Context::takeFrom(Pool<T>& p) {
  if (p.free.empty() && !stealOldestVoice()) return nullptr;
  if (p.free.empty()) return nullptr;
  T* n = p.free.back();
  p.free.pop_back();
  return n;
}

void Context::adopt(Node& n) {
  n.nOuts = 0;
  n.in.clear();
  n.ctx = this;
  if (open_) {
    n.owner = open_;
    open_->nodes[open_->n++] = &n;
  } else {
    n.owner = nullptr;
    staticDirty_ = true;
  }
}

template <class T> T& Context::makeNode(Pool<T>& p, T& dummy) {
  if (!open_) {
    auto up = std::make_unique<T>();
    T& n = *up;
    n.ctx = this;
    static_.push_back(std::move(up));
    initParams(n);
    adopt(n);
    return n;
  }
  if (open_->n >= Voice::kMaxNodes) { ++stats_.droppedNodes; return dummy; }
  T* n = takeFrom(p);
  if (!n) { ++stats_.droppedNodes; return dummy; }
  initParams(*n);
  adopt(*n);
  return *n;
}

GainNode& Context::gain(float v) {
  GainNode& n = makeNode(gains_, dummyGain_);
  n.gain.setValue(v);
  return n;
}

BiquadNode& Context::biquad(BiquadType t, float frequency) {
  BiquadNode& n = makeNode(biquads_, dummyBiquad_);
  n.resetState();
  n.type = t;
  n.frequency.setValue(frequency);
  return n;
}

BiquadNode& Context::biquad(BiquadType t, float frequency, float q) {
  BiquadNode& n = biquad(t, frequency);
  n.Q.setValue(q);
  return n;
}

OscillatorNode& Context::osc(OscType t, float frequency) {
  OscillatorNode& n = makeNode(oscs_, dummyOsc_);
  n.resetState();
  n.startFrame = n.stopFrame = kNever;
  n.setType(t);
  n.frequency.setValue(frequency);
  return n;
}

StereoPannerNode& Context::panner(float pan) {
  StereoPannerNode& n = makeNode(panners_, dummyPanner_);
  n.pan.setValue(pan);
  return n;
}

BufferSourceNode& Context::bufferSource(const AudioBuffer* b) {
  BufferSourceNode& n = makeNode(sources_, dummySource_);
  n.resetState();
  n.startFrame = n.stopFrame = kNever;
  n.buffer = b;
  return n;
}

WaveShaperNode& Context::waveShaper() {
  auto up = std::make_unique<WaveShaperNode>();
  WaveShaperNode& n = *up;
  static_.push_back(std::move(up));
  adopt(n);
  return n;
}

DelayNode& Context::delay(double maxTime) {
  auto up = std::make_unique<DelayNode>(sr_, maxTime);
  DelayNode& n = *up;
  n.delayTime.init(&time_, sr_, 0, 0, static_cast<float>(maxTime));
  n.delayTime.owner = &n;
  static_.push_back(std::move(up));
  adopt(n);
  return n;
}

ConvolverNode& Context::convolver() {
  auto up = std::make_unique<ConvolverNode>();
  ConvolverNode& n = *up;
  static_.push_back(std::move(up));
  adopt(n);
  return n;
}

CompressorNode& Context::compressor() {
  auto up = std::make_unique<CompressorNode>(static_cast<float>(sr_));
  CompressorNode& n = *up;
  const auto K = AudioParam::Rate::K;
  n.threshold.init(&time_, sr_, -24, -100, 0, K);
  n.knee.init(&time_, sr_, 30, 0, 40, K);
  n.ratio.init(&time_, sr_, 12, 1, 20, K);
  n.attack.init(&time_, sr_, 0.003f, 0, 1, K);
  n.release.init(&time_, sr_, 0.25f, 0, 1, K);
  for (AudioParam* p : {&n.threshold, &n.knee, &n.ratio, &n.attack, &n.release}) p->owner = &n;
  static_.push_back(std::move(up));
  adopt(n);
  return n;
}

// --- voices -------------------------------------------------------------------------------
void Context::beginVoice() {
  assert(!open_ && "voices do not nest");
  if (freeVoices_.empty()) stealOldestVoice();
  if (freeVoices_.empty()) { open_ = nullptr; return; }
  open_ = freeVoices_.back();
  freeVoices_.pop_back();
  open_->n = 0;
  open_->serial = ++serial_;
}

void Context::endVoice() {
  Voice* v = open_;
  open_ = nullptr;
  if (!v) return;
  if (v->n == 0) { freeVoices_.push_back(v); return; }
  sortVoice(*v);
  int64_t end = std::numeric_limits<int64_t>::min();
  for (int i = 0; i < v->n; ++i) end = std::max(end, v->nodes[i]->sourceEnd());
  if (end == std::numeric_limits<int64_t>::min() || end == kNever) {
    ++stats_.leakedVoices;
    end = frame_ + static_cast<int64_t>(60 * sr_);
  }
  v->end = end + voiceTail_;
  active_.push_back(v);
}

void Context::releaseVoice(Voice* v) {
  for (int i = 0; i < v->n; ++i) {
    Node* n = v->nodes[i];
    switch (n->kind) {
      case Node::Kind::Gain: gains_.free.push_back(static_cast<GainNode*>(n)); break;
      case Node::Kind::Biquad: biquads_.free.push_back(static_cast<BiquadNode*>(n)); break;
      case Node::Kind::Oscillator: oscs_.free.push_back(static_cast<OscillatorNode*>(n)); break;
      case Node::Kind::Panner: panners_.free.push_back(static_cast<StereoPannerNode*>(n)); break;
      case Node::Kind::BufferSource: sources_.free.push_back(static_cast<BufferSourceNode*>(n)); break;
      default: break;
    }
  }
  v->n = 0;
  freeVoices_.push_back(v);
}

bool Context::stealOldestVoice() {
  if (active_.empty()) return false;
  Voice* v = active_.front();
  active_.erase(active_.begin());
  releaseVoice(v);
  ++stats_.stolenVoices;
  return true;
}

// --- ordering -----------------------------------------------------------------------------
void Context::noteEdge(Node* from, Node* to, AudioParam* p) {
  Node* target = to ? to : static_cast<Node*>(p->owner);
  // Voices may feed the static graph; the static graph must never feed a voice.
  assert(!(from->owner == nullptr && target && target->owner != nullptr));
  assert(!(from->owner && target && target->owner && target->owner != from->owner));
  if (!from->owner) staticDirty_ = true;
}

void Context::sortStatic() {
  const size_t n = static_.size();
  std::vector<int> indeg(n, 0);
  std::vector<Node*> nodes(n);
  for (size_t i = 0; i < n; ++i) nodes[i] = static_[i].get();
  auto indexOf = [&](Node* x) -> int {
    for (size_t i = 0; i < n; ++i) if (nodes[i] == x) return static_cast<int>(i);
    return -1;
  };
  std::vector<std::vector<int>> adj(n);
  for (size_t i = 0; i < n; ++i) {
    for (int e = 0; e < nodes[i]->nOuts; ++e) {
      const Node::Edge& ed = nodes[i]->outs[e];
      Node* t = paramOwner(ed);
      if (!t) continue;
      if (ed.node && t->breaksCycles()) continue;  // audio input of a delay: not a dependency
      const int j = indexOf(t);
      if (j < 0) continue;
      adj[i].push_back(j);
      ++indeg[j];
    }
  }
  staticOrder_.clear();
  std::vector<int> queue;
  for (size_t i = 0; i < n; ++i) if (indeg[i] == 0) queue.push_back(static_cast<int>(i));
  for (size_t q = 0; q < queue.size(); ++q) {
    const int i = queue[q];
    if (nodes[i] != destination_) staticOrder_.push_back(nodes[i]);
    for (int j : adj[i]) if (--indeg[j] == 0) queue.push_back(j);
  }
  // Nodes in a cycle without a delay cannot be ordered: append them (and flag in debug).
  for (size_t i = 0; i < n; ++i) {
    if (indeg[i] > 0 && nodes[i] != destination_) { assert(false && "cycle without delay"); staticOrder_.push_back(nodes[i]); }
  }
  postNodes_.clear();
  for (Node* x : staticOrder_) if (x->breaksCycles()) postNodes_.push_back(x);
  // Audio edges into a delay from a node processed after it close a cycle: mark them late.
  for (size_t i = 0; i < staticOrder_.size(); ++i) {
    Node* u = staticOrder_[i];
    for (int e = 0; e < u->nOuts; ++e) {
      Node::Edge& ed = u->outs[e];
      ed.late = false;
      if (!ed.node || !ed.node->breaksCycles()) continue;
      for (size_t j = 0; j < i; ++j) if (staticOrder_[j] == ed.node) { ed.late = true; break; }
    }
  }
  staticDirty_ = false;
}

void Context::sortVoice(Voice& v) {
  int indeg[Voice::kMaxNodes] = {0};
  auto local = [&](Node* x) -> int {
    for (int i = 0; i < v.n; ++i) if (v.nodes[i] == x) return i;
    return -1;
  };
  for (int i = 0; i < v.n; ++i)
    for (int e = 0; e < v.nodes[i]->nOuts; ++e) {
      const int j = local(paramOwner(v.nodes[i]->outs[e]));
      if (j >= 0) ++indeg[j];
    }
  int q = 0, count = 0;
  uint8_t queue[Voice::kMaxNodes];
  for (int i = 0; i < v.n; ++i) if (indeg[i] == 0) queue[count++] = static_cast<uint8_t>(i);
  while (q < count) {
    const int i = queue[q++];
    for (int e = 0; e < v.nodes[i]->nOuts; ++e) {
      const int j = local(paramOwner(v.nodes[i]->outs[e]));
      if (j >= 0 && --indeg[j] == 0) queue[count++] = static_cast<uint8_t>(j);
    }
  }
  for (int i = 0; i < v.n && count < v.n; ++i) if (indeg[i] > 0) queue[count++] = static_cast<uint8_t>(i);
  for (int i = 0; i < v.n; ++i) v.order[i] = queue[i];
}

// --- rendering ----------------------------------------------------------------------------
void Context::push(Node& n, const Bus& out) {
  if (out.silent) return;
  for (int e = 0; e < n.nOuts; ++e) {
    const Node::Edge& ed = n.outs[e];
    if (ed.param) ed.param->mod.accumulate(out);
    else if (ed.late) static_cast<DelayNode*>(ed.node)->inLate.accumulate(out);
    else ed.node->in.accumulate(out);
  }
}

void Context::render(float* left, float* right) {
  if (staticDirty_) sortStatic();
  int nodes = 0;
  for (Voice* v : active_) {
    for (int i = 0; i < v->n; ++i) {
      Node* n = v->nodes[v->order[i]];
      PROF_BEGIN(n)
      n->process(*this, out_);
      PROF_END(n)
      push(*n, out_);
    }
    nodes += v->n;
  }
  for (Node* n : staticOrder_) {
    PROF_BEGIN(n)
    n->process(*this, out_);
    PROF_END(n)
    push(*n, out_);
  }
  for (Node* n : postNodes_) n->postProcess(*this);

  Bus& d = destination_->in;
  if (d.silent) {
    std::fill(left, left + kQ, 0.0f);
    std::fill(right, right + kQ, 0.0f);
  } else {
    std::copy(d.d[0], d.d[0] + kQ, left);
    std::copy(d.d[d.ch > 1 ? 1 : 0], d.d[d.ch > 1 ? 1 : 0] + kQ, right);
  }
  d.clear();

  frame_ += kQ;
  time_ = static_cast<double>(frame_) / sr_;

  size_t w = 0;
  for (size_t r = 0; r < active_.size(); ++r) {
    Voice* v = active_[r];
    if (v->end <= frame_) releaseVoice(v);
    else active_[w++] = v;
  }
  active_.resize(w);
  stats_.activeVoices = static_cast<int>(active_.size());
  stats_.activeNodes = nodes + static_cast<int>(staticOrder_.size());
}

}  // namespace alt::wa
