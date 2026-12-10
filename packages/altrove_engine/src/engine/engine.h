// The engine: owns the audio graph and the generative world, runs on the audio thread, receives
// commands and publishes snapshots, the persisted state and events. Rendering always happens in
// 128-frame quanta regardless of the callback size; the world ticks every 0.1 s of audio time.
#pragma once

#include <atomic>
#include <cstdint>
#include <memory>
#include <string>

#include "bridge/altrove_engine.h"
#include "core/event_ring.h"
#include "core/spsc.h"
#include "wa/context.h"
#include "world/state.h"
#include "world/world.h"

namespace alt {

struct EngineOptions {
  uint32_t diceSeed = 0;      // 0: from the clock (production); tests pass a fixed seed
  bool worker = true;         // impulse responses on a worker thread
  bool controlOnly = false;   // tests: run the world without rendering audio
};

class Engine final : public EventSink {
 public:
  explicit Engine(double sampleRate, EngineOptions options = {});
  ~Engine() override;

  double sampleRate() const { return ctx_.sampleRate(); }
  wa::Context& context() { return ctx_; }
  World& world() { return *world_; }

  // Before the output starts: S from JSON (merged like take()), dream, initAudio.
  void loadState(const std::string& json, const uint32_t seedHashes[ref::kEnvCount]);
  bool loaded() const { return world_->loaded(); }

  // Audio thread: fills `frames` interleaved stereo frames.
  void render(float* interleaved, int frames);

  // Any thread.
  bool post(const AltCommand& c) { return commands_.push(c); }
  AltSnapshot snapshot() const { return snapshot_.read(); }
  std::string stateJson() const { return state_.read().toJson(); }
  int readEvents(AltEvent* out, int cap, uint64_t* cursor) const { return events_.read(out, cap, cursor); }
  void diagnostics(AltDiagnostics& d) const;

  // Output layer.
  void setRunning(bool r) { running_.store(r); }
  void addXruns(int64_t n) { xruns_.fetch_add(n, std::memory_order_relaxed); }
  void setOutputLatencyMs(double ms) { latencyMs_.store(ms, std::memory_order_relaxed); }
  void setPerformanceMode(int m) { perfMode_.store(m, std::memory_order_relaxed); }

  // Frame of control tick k: the first quantum boundary at or after k * 0.1 s (ARCHITECTURE §3.1).
  static int64_t tickFrame(int64_t k, double sampleRate);

  // EventSink (audio thread).
  void push(const AltEvent& e) override { events_.push(e); }

 private:
  void renderQuantum();
  void apply(const AltCommand& c);
  void publish();

  wa::Context ctx_;
  EngineOptions options_;
  std::unique_ptr<JobRunner> jobs_;
  std::unique_ptr<World> world_;
  alignas(16) float qL_[wa::kQ];
  alignas(16) float qR_[wa::kQ];
  int qPos_ = wa::kQ;
  int64_t nextTick_ = 1;
  int publishedVersion_ = -1;

  float duck_ = 1, duckTarget_ = 1, duckCoef_ = 0;

  SpscRing<AltCommand, 512> commands_;
  Seqlock<AltSnapshot> snapshot_;
  Seqlock<State> state_;
  EventRing<AltEvent, 4096> events_;

  std::atomic<bool> running_{false};
  std::atomic<int64_t> callbacks_{0}, frames_{0}, xruns_{0}, clamped_{0}, nonfinite_{0};
  std::atomic<int64_t> stolen_{0}, dropped_{0}, leaked_{0};
  std::atomic<double> maxCallbackMs_{0}, loadAvg_{0}, loadMax_{0}, latencyMs_{-1};
  std::atomic<int> callbackFrames_{0}, perfMode_{0};
  // Load is measured over windows of >= 100 ms of audio: Android delivers callbacks of very
  // different sizes (down to a few frames), and a single quantum rendered for a tiny callback
  // would otherwise read as an overload.
  double windowRenderMs_ = 0;
  int64_t windowFrames_ = 0;
};

}  // namespace alt
