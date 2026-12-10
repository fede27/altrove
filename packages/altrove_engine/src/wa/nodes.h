// The Web Audio nodes used by the reference, with Web Audio / Chromium semantics.
// See docs/ARCHITECTURE.md §4.2 for the list of behaviours that matter for the sound.
#pragma once

#include <atomic>
#include <cstdint>
#include <limits>
#include <memory>
#include <vector>

#include "bus.h"
#include "compressor.h"
#include "convolver_engine.h"
#include "param.h"
#include "periodic_wave.h"

namespace alt::wa {

class Context;
struct Voice;

enum class Rounding { Nearest, Down, Up };
int64_t timeToSampleFrame(double time, double sampleRate, Rounding mode);

constexpr int64_t kNever = std::numeric_limits<int64_t>::max();

// Immutable sample data (AudioBuffer). Created off the audio thread.
struct AudioBuffer {
  int channels = 1;
  int length = 0;
  double sampleRate = 48000;
  std::vector<float> data[2];
  double duration() const { return length / sampleRate; }
  static std::shared_ptr<AudioBuffer> make(int channels, int length, double sampleRate);
};

class Node {
 public:
  enum class Kind : uint8_t { Gain, Biquad, Oscillator, Panner, BufferSource, WaveShaper, Delay, Convolver, Compressor, Destination };
  static constexpr int kMaxOuts = 8;

  explicit Node(Kind k) : kind(k) {}
  virtual ~Node() = default;

  // node.connect(node) returns the destination (for JS-style chaining).
  template <class T> T& connect(T& dst) { link(&dst, nullptr); return dst; }
  // node.connect(param)
  void connect(AudioParam& p) { link(nullptr, &p); }

  // Renders one quantum into `out`; must leave `in` cleared.
  virtual void process(Context& c, Bus& out) = 0;
  virtual void postProcess(Context&) {}
  virtual bool breaksCycles() const { return false; }  // delay: its input is not a dependency
  // Silent-subgraph culling: called instead of process() when nothing downstream needs this node
  // this quantum. Advances automation (SetTarget is stateful) and running phases; no output.
  virtual void skip(Context& c);
  // A gain stuck at exactly 0 for the whole quantum does not need its input.
  virtual bool blocksInput(int64_t) { return false; }
  bool needed = true;
  virtual int64_t sourceEnd() const { return std::numeric_limits<int64_t>::min(); }  // sources: end frame

  const Kind kind;
  // `late`: back edge of a cycle into a delay. Chromium pulls the graph from the destination and a
  // node reached twice in one quantum returns its previous output, so feedback arrives one quantum
  // later; late edges reproduce that (set by Context::sortStatic).
  struct Edge { Node* node; AudioParam* param; bool late = false; };
  Edge outs[kMaxOuts];
  int nOuts = 0;
  Bus in;
  // Chromium's channel counts follow the *enabled* connections, silent ones included: a stereo
  // buffer source counts as 2 channels before it starts, and once it has finished its outputs are
  // disabled, so the nodes below fall back to the remaining inputs (often mono). Voice panners
  // pick their panning law and voice biquads re-initialise their state from these counts.
  int declIn = 0, declInSnap = 0, declOut = 1;
  int nIn = 0;  // incoming audio connections
  Voice* owner = nullptr;
  Context* ctx = nullptr;

 protected:
  void link(Node* n, AudioParam* p);
};

// --- scheduled sources ---------------------------------------------------------------
class ScheduledSource : public Node {
 public:
  using Node::Node;
  void start(double when);
  void stop(double when);
  int64_t sourceEnd() const override { return stopFrame; }
  int64_t startFrame = kNever;
  double startTime = 0;
  int64_t stopFrame = kNever;
};

class GainNode final : public Node {
 public:
  GainNode() : Node(Kind::Gain) {}
  void process(Context& c, Bus& out) override;
  void skip(Context& c) override;
  bool blocksInput(int64_t frame) override {
    float v;
    return gain.inputs() == 0 && gain.isConstantAt(frame, v) && v == 0;
  }
  AudioParam gain;
};

enum class BiquadType { Lowpass, Highpass, Bandpass, Lowshelf };

class BiquadNode final : public Node {
 public:
  BiquadNode() : Node(Kind::Biquad) {}
  void process(Context& c, Bus& out) override;
  void skip(Context& c) override;
  void resetState();
  BiquadType type = BiquadType::Lowpass;
  AudioParam frequency, Q, gain, detune;

 private:
  void coefficients(double f, double q, double g, double det, double* co) const;
  double x1_[2]{}, x2_[2]{}, y1_[2]{}, y2_[2]{};
  int lastCh_ = 1;
  int lastDecl_ = 0;
  bool ringing_ = false;
};

class OscillatorNode final : public ScheduledSource {
 public:
  OscillatorNode() : ScheduledSource(Kind::Oscillator) {}
  void process(Context& c, Bus& out) override;
  void skip(Context& c) override;
  void setType(OscType t);
  OscType type = OscType::Sine;
  AudioParam frequency, detune;
  void resetState() { index_ = 0; started_ = false; }

 private:
  const PeriodicWave* wave_ = nullptr;
  double index_ = 0;
  bool started_ = false;
};

class StereoPannerNode final : public Node {
 public:
  StereoPannerNode() : Node(Kind::Panner) {}
  void process(Context& c, Bus& out) override;
  void skip(Context& c) override;
  AudioParam pan;
};

class BufferSourceNode final : public ScheduledSource {
 public:
  BufferSourceNode() : ScheduledSource(Kind::BufferSource) {}
  void process(Context& c, Bus& out) override;
  void skip(Context& c) override;
  void start(double when, double offset = 0);
  int64_t sourceEnd() const override;
  const AudioBuffer* buffer = nullptr;
  bool loop = false;
  AudioParam playbackRate, detune;  // k-rate
  void resetState() { index_ = 0; finished_ = false; started_ = false; offset_ = 0; offsetIndex_ = 0; loop = false; buffer = nullptr; }
  bool ended(int64_t frame) const { return finished_ || frame >= stopFrame; }

 private:
  double index_ = 0;
  double offset_ = 0;
  double offsetIndex_ = 0;
  bool finished_ = false;
  bool started_ = false;
};

class WaveShaperNode final : public Node {
 public:
  WaveShaperNode() : Node(Kind::WaveShaper) { curve_.reserve(65536); }
  void process(Context& c, Bus& out) override;
  // Copies the curve into storage reserved up front: real-time safe for up to 65536 points,
  // so apply() can reshape the tape saturation on the audio thread (L393).
  void setCurve(const float* data, size_t n) { curve_.assign(data, data + n); }
  void setCurve(const std::vector<float>& c) { setCurve(c.data(), c.size()); }

 private:
  std::vector<float> curve_;
};

class DelayNode final : public Node {
 public:
  DelayNode(double sampleRate, double maxDelay);
  void process(Context& c, Bus& out) override;
  void postProcess(Context& c) override;
  bool breaksCycles() const override { return true; }
  AudioParam delayTime;
  Bus inLate;  // feedback pushed this quantum, written together with the next quantum's input

 private:
  Bus late_;   // feedback from the previous quantum
  std::vector<float> buf_[2];
  size_t size_;
  size_t write_ = 0;
  int64_t lastSound_ = std::numeric_limits<int64_t>::min() / 2;
  double maxDelay_;
};

// Convolver kernel: two channel engines plus Chromium's normalisation scale.
struct ConvolverKernel {
  std::unique_ptr<PartitionedConvolver> ch[2];
  size_t length = 0;
  static std::unique_ptr<ConvolverKernel> fromBuffer(const AudioBuffer& ir, bool normalize);
  static float normalizationScale(const AudioBuffer& ir);
};

class ConvolverNode final : public Node {
 public:
  ConvolverNode() : Node(Kind::Convolver) {}
  void process(Context& c, Bus& out) override;
  // Hands over a new kernel (built on a worker); the old one is returned for disposal off-thread.
  std::unique_ptr<ConvolverKernel> swapKernel(std::unique_ptr<ConvolverKernel> k);

 private:
  std::unique_ptr<ConvolverKernel> kernel_;
  int64_t lastSound_ = std::numeric_limits<int64_t>::min() / 2;
};

class CompressorNode final : public Node {
 public:
  explicit CompressorNode(float sampleRate) : Node(Kind::Compressor), kernel_(sampleRate) {}
  void process(Context& c, Bus& out) override;
  AudioParam threshold, knee, ratio, attack, release;  // k-rate
  float reduction() const { return kernel_.reduction(); }

 private:
  CompressorKernel kernel_;
};

class DestinationNode final : public Node {
 public:
  DestinationNode() : Node(Kind::Destination) {}
  void process(Context&, Bus& out) override { out = in; in.clear(); }
};

}  // namespace alt::wa
