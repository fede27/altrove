// AudioParam with the Web Audio automation timeline (spec §1.6, "Computation of Value").
//
// Real-time safe: fixed-capacity event list, no allocation. All methods are called on the
// audio thread (the generative logic runs there too, see docs/ARCHITECTURE.md §3.1).
#pragma once

#include <cstdint>
#include <limits>

#include "bus.h"

namespace alt::wa {

class AudioParam {
 public:
  enum class Rate : uint8_t { A, K };
  static constexpr int kMaxEvents = 32;

  // `clock` points to the context's currentTime (seconds), used by `.value =` and ramps
  // scheduled without a preceding event.
  void init(const double* clock, double sampleRate, float value,
            float minValue = -std::numeric_limits<float>::max(),
            float maxValue = std::numeric_limits<float>::max(), Rate rate = Rate::A);

  // --- JS API -------------------------------------------------------------------
  void setValue(float v);  // param.value = v
  float value() const { return last_; }
  AudioParam& setValueAtTime(float v, double t);
  AudioParam& linearRampToValueAtTime(float v, double t);
  AudioParam& exponentialRampToValueAtTime(float v, double t);
  AudioParam& setTargetAtTime(float target, double t, double timeConstant);
  AudioParam& cancelScheduledValues(double t);

  // --- render -------------------------------------------------------------------
  // Computes this quantum's values starting at `frame0`. Returns a pointer to 128 values
  // written into `scratch`, or nullptr when the value is constant (returned in `constant`).
  const float* process(int64_t frame0, float* scratch, float& constant);

  // True if the param will produce a constant value equal to `v` for the quantum at frame0
  // (no events in range, no modulation). Used to skip silent subgraphs.
  bool isConstantAt(int64_t frame0, float& v) const;

  // Audio-rate modulation input (nodes connected to the param), summed then down-mixed.
  Bus mod;
  void addInput() { ++inputs_; }
  int inputs() const { return inputs_; }

  void* owner = nullptr;  // the Node this param belongs to (graph ordering)

  int eventCount() const { return n_; }
  int droppedEvents() const { return dropped_; }
  void reset(float value);  // back to a fresh state (voice pools)

 private:
  enum class Type : uint8_t { Set, Linear, Exponential, Target };
  struct Event {
    Type type;
    double time;      // event time (for ramps: end time)
    float value;      // value / target
    double tau;       // time constant (Target)
    double callTime;  // context time when scheduled
  };

  void insert(const Event& e);
  void anchorRampStart();
  void startNext(double t);        // the first unstarted event becomes the anchor
  double segmentValue(double t) const;
  bool nextIsRamp() const { return next() < n_ && (ev_[next()].type == Type::Linear || ev_[next()].type == Type::Exponential); }
  int next() const { return anchored_ ? 1 : 0; }
  void rampStart(double& t0, double& v0) const;

  const double* clock_ = nullptr;
  double sr_ = 48000;
  float min_ = 0, max_ = 0;
  Rate rate_ = Rate::A;
  float intrinsic_ = 0;   // [[intrinsic value]], follows the timeline after each quantum
  float last_ = 0;        // last computed value (what .value returns)
  Event ev_[kMaxEvents];
  int n_ = 0;
  bool anchored_ = false;     // ev_[0] has started
  double anchorStart_ = 0;    // value at the anchor start (Target)
  bool targetFresh_ = false;  // the anchor is a SetTarget that has not produced a frame yet
  float lastOut_ = 0;         // value of the previous frame (Chromium continues SetTarget from it)
  int inputs_ = 0;
  int dropped_ = 0;
};

}  // namespace alt::wa
