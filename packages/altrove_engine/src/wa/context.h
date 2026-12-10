// The audio graph: an AudioContext equivalent with a static graph (built once, like initAudio)
// and short-lived voices (the nodes created by each note), allocated from fixed pools.
//
// Processing order per quantum: every active voice (its nodes in topological order), then
// the static graph in topological order, then delay write-backs. Voices only push into static
// nodes, never the other way, so freeing a voice can never leave a dangling pointer.
#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <vector>

#include "nodes.h"

namespace alt::wa {

struct Voice {
  static constexpr int kMaxNodes = 64;
  Node* nodes[kMaxNodes];
  uint8_t order[kMaxNodes];
  int n = 0;
  int64_t end = kNever;
  uint32_t serial = 0;
};

struct PoolSizes {
  int voices = 512;
  int gains = 1536;
  int biquads = 512;
  int oscillators = 1024;
  int panners = 384;
  int bufferSources = 768;
};

struct GraphStats {
  int activeVoices = 0;
  int activeNodes = 0;
  long long stolenVoices = 0;
  long long droppedNodes = 0;  // node requests that could not be served (voice full)
  long long droppedEdges = 0;
  long long leakedVoices = 0;  // voices without a finite end (bug guard)
};

class Context {
 public:
  explicit Context(double sampleRate, PoolSizes sizes = {});
  ~Context();
  Context(const Context&) = delete;
  Context& operator=(const Context&) = delete;

  double sampleRate() const { return sr_; }
  double currentTime() const { return time_; }
  int64_t currentFrame() const { return frame_; }
  const double* clock() const { return &time_; }

  // --- node factories (inside beginVoice/endVoice the node belongs to that voice) ---------
  GainNode& gain(float v = 1);
  BiquadNode& biquad(BiquadType t, float frequency = 350);
  BiquadNode& biquad(BiquadType t, float frequency, float q);
  OscillatorNode& osc(OscType t, float frequency = 440);
  StereoPannerNode& panner(float pan = 0);
  BufferSourceNode& bufferSource(const AudioBuffer* b = nullptr);
  WaveShaperNode& waveShaper();
  DelayNode& delay(double maxTime);
  ConvolverNode& convolver();
  CompressorNode& compressor();
  DestinationNode& destination() { return *destination_; }

  void beginVoice();
  void endVoice();
  struct VoiceScope {
    Context& c;
    explicit VoiceScope(Context& ctx) : c(ctx) { c.beginVoice(); }
    ~VoiceScope() { c.endVoice(); }
  };

  // Renders one quantum (kQ frames) of stereo output and advances the clock.
  void render(float* left, float* right);
  // Advances the clock by one quantum without processing (control-only tests); voices still expire.
  void skip();

  const PeriodicWave& wave(OscType t) const { return *waves_[static_cast<int>(t)]; }
  float* scratch(int i) { return scratch_[i]; }
  const GraphStats& stats() const { return stats_; }
  void setVoiceTail(double seconds) { voiceTail_ = static_cast<int64_t>(seconds * sr_); }
  // Silent-subgraph culling (on by default): skip nodes whose output reaches only zero gains.
  void setCulling(bool on) { cull_ = on; }

  // Called by nodes.
  void noteEdge(Node* from, Node* to, AudioParam* p);
  void noteDroppedEdge() { ++stats_.droppedEdges; }

 private:
  template <class T> struct Pool {
    std::vector<std::unique_ptr<T>> items;
    std::vector<T*> free;
  };
  template <class T> T* takeFrom(Pool<T>& p);
  template <class T> T& makeNode(Pool<T>& p, T& dummy);
  void adopt(Node& n);
  void releaseVoice(Voice* v);
  bool stealOldestVoice();
  void sortStatic();
  void sortVoice(Voice& v);
  void initParams(GainNode& n);
  void initParams(BiquadNode& n);
  void initParams(OscillatorNode& n);
  void initParams(StereoPannerNode& n);
  void initParams(BufferSourceNode& n);
  void push(Node& n, const Bus& out);
  void declare(Node& n);
  void markNeeded();
  void reap();

  double sr_;
  double time_ = 0;
  int64_t frame_ = 0;
  int64_t voiceTail_;

  std::array<std::unique_ptr<PeriodicWave>, 4> waves_;
  alignas(16) float scratch_[6][kQ];
  Bus out_;

  std::vector<std::unique_ptr<Node>> static_;
  std::vector<Node*> staticOrder_;
  std::vector<Node*> postNodes_;
  bool staticDirty_ = true;
  bool cull_ = true;
  DestinationNode* destination_ = nullptr;

  Pool<GainNode> gains_;
  Pool<BiquadNode> biquads_;
  Pool<OscillatorNode> oscs_;
  Pool<StereoPannerNode> panners_;
  Pool<BufferSourceNode> sources_;
  std::vector<std::unique_ptr<Voice>> voiceStore_;
  std::vector<Voice*> freeVoices_;
  std::vector<Voice*> active_;  // creation order
  Voice* open_ = nullptr;
  uint32_t serial_ = 0;

  // Inert nodes handed out when a voice is full: valid targets that are never processed.
  GainNode dummyGain_;
  BiquadNode dummyBiquad_;
  OscillatorNode dummyOsc_;
  StereoPannerNode dummyPanner_;
  BufferSourceNode dummySource_;

  GraphStats stats_;
};

}  // namespace alt::wa
