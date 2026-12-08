// The engine: owns the audio graph, runs on the audio thread, receives commands and publishes
// snapshots. Rendering always happens in 128-frame quanta regardless of the callback size, and
// the control tick (the reference's setInterval(tick,100)) runs every 0.1 s of audio time.
#pragma once

#include <atomic>
#include <cstdint>

#include "bridge/altrove_engine.h"
#include "core/spsc.h"
#include "wa/context.h"

namespace alt {

class Engine {
 public:
  explicit Engine(double sampleRate);
  ~Engine();

  double sampleRate() const { return ctx_.sampleRate(); }
  wa::Context& context() { return ctx_; }

  // Audio thread: fills `frames` interleaved stereo frames.
  void render(float* interleaved, int frames);

  // Any thread.
  bool post(const AltCommand& c) { return commands_.push(c); }
  AltSnapshot snapshot() const { return snapshot_.read(); }
  void diagnostics(AltDiagnostics& d) const;

  // Output layer.
  void setRunning(bool r) { running_.store(r); }
  void addXruns(int64_t n) { xruns_.fetch_add(n, std::memory_order_relaxed); }
  void setOutputLatencyMs(double ms) { latencyMs_.store(ms, std::memory_order_relaxed); }
  void setPerformanceMode(int m) { perfMode_.store(m, std::memory_order_relaxed); }

  // Frame of control tick k: the first quantum boundary at or after k * 0.1 s (ARCHITECTURE §3.1).
  static int64_t tickFrame(int64_t k, double sampleRate);
  int64_t ticks() const { return nextTick_ - 1; }

 private:
  void renderQuantum();
  void apply(const AltCommand& c);
  void tick();

  wa::Context ctx_;
  alignas(16) float qL_[wa::kQ];
  alignas(16) float qR_[wa::kQ];
  int qPos_ = wa::kQ;
  int64_t nextTick_ = 1;

  // Engine-level stages after the graph.
  float duck_ = 1, duckTarget_ = 1, duckCoef_ = 0;
  wa::GainNode* testTone_ = nullptr;

  SpscRing<AltCommand, 512> commands_;
  Seqlock<AltSnapshot> snapshot_;

  std::atomic<bool> running_{false};
  std::atomic<int64_t> callbacks_{0}, frames_{0}, xruns_{0}, clamped_{0}, nonfinite_{0};
  std::atomic<int64_t> stolen_{0}, dropped_{0}, leaked_{0};  // copied from the graph stats by the audio thread
  std::atomic<double> maxCallbackMs_{0}, loadAvg_{0}, loadMax_{0}, latencyMs_{-1};
  std::atomic<int> callbackFrames_{0}, perfMode_{0};
};

}  // namespace alt
