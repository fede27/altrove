#include "engine.h"

#include "engine/worker.h"

#include <chrono>
#include <cmath>

#if defined(__aarch64__)
#include <cstdint>
#elif defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
#include <xmmintrin.h>
#endif

namespace alt {

namespace {

// Flush denormals to zero for the duration of a render (decaying filters and reverb tails).
class ScopedFlushDenormals {
 public:
  ScopedFlushDenormals() {
#if defined(__aarch64__)
    uint64_t fpcr;
    __asm__ __volatile__("mrs %0, fpcr" : "=r"(fpcr));
    saved_ = fpcr;
    fpcr |= (1ull << 24);
    __asm__ __volatile__("msr fpcr, %0" : : "r"(fpcr));
#elif defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
    saved_ = _mm_getcsr();
    _mm_setcsr(static_cast<unsigned>(saved_) | 0x8040);  // FTZ | DAZ
#endif
  }
  ~ScopedFlushDenormals() {
#if defined(__aarch64__)
    __asm__ __volatile__("msr fpcr, %0" : : "r"(saved_));
#elif defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
    _mm_setcsr(static_cast<unsigned>(saved_));
#endif
  }

 private:
  uint64_t saved_ = 0;
};

int64_t monotonicNs() {
  return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

template <class T> void atomicMax(std::atomic<T>& a, T v) {
  T cur = a.load(std::memory_order_relaxed);
  while (v > cur && !a.compare_exchange_weak(cur, v, std::memory_order_relaxed)) {}
}

}  // namespace

Engine::Engine(double sampleRate, EngineOptions options) : ctx_(sampleRate), options_(options) {
  duckCoef_ = static_cast<float>(1 - std::exp(-1.0 / (0.3 / 5 * sampleRate)));  // ~0.3 s to settle
  uint32_t seed = options.diceSeed;
  if (!seed) seed = static_cast<uint32_t>(monotonicNs() ^ (monotonicNs() >> 32)) | 1u;
  world_ = std::make_unique<World>(ctx_, seed);
  if (options.worker) {
    jobs_ = std::make_unique<WorkerJobs>(sampleRate, seed ^ 0x5EED1234u);
    world_->setJobs(jobs_.get());
  }
  world_->setEvents(this);
  AltSnapshot s{};
  s.sample_rate = sampleRate;
  snapshot_.write(s);
  state_.write(world_->state());
}

Engine::~Engine() = default;

int64_t Engine::tickFrame(int64_t k, double sampleRate) {
  const double f = std::ceil(static_cast<double>(k) * sampleRate / 10.0 / wa::kQ);
  return static_cast<int64_t>(f) * wa::kQ;
}

void Engine::loadState(const std::string& json, const uint32_t seedHashes[ref::kEnvCount]) {
  State s = State::defaults();
  s.merge(json);
  world_->load(s, seedHashes);
  publish();
}

void Engine::apply(const AltCommand& c) {
  switch (c.type) {
    case ALT_CMD_DUCK:
      duckTarget_ = static_cast<float>(c.value);
      break;
    case ALT_CMD_TEST_TONE:
    case ALT_CMD_MASTER:
      break;
    default:
      world_->command(c);
      break;
  }
}

void Engine::publish() {
  const auto& st = ctx_.stats();
  AltSnapshot s{};
  s.engine_time = ctx_.currentTime();
  s.engine_frame = ctx_.currentFrame();
  s.monotonic_ns = monotonicNs();
  s.sample_rate = ctx_.sampleRate();
  s.running = running_.load(std::memory_order_relaxed);
  s.active_voices = st.activeVoices;
  s.active_nodes = st.activeNodes;
  world_->fillSnapshot(s);
  s.world_audio_time = static_cast<double>(tickFrame(world_->tickIndex(), ctx_.sampleRate())) / ctx_.sampleRate();
  snapshot_.write(s);
  if (world_->stateVersion() != publishedVersion_) {
    publishedVersion_ = world_->stateVersion();
    state_.write(world_->state());
  }
  stolen_.store(st.stolenVoices, std::memory_order_relaxed);
  dropped_.store(st.droppedNodes, std::memory_order_relaxed);
  leaked_.store(st.leakedVoices, std::memory_order_relaxed);
}

void Engine::renderQuantum() {
  AltCommand c;
  while (commands_.pop(c)) apply(c);
  if (world_->loaded()) {
    while (tickFrame(nextTick_, ctx_.sampleRate()) <= ctx_.currentFrame()) {
      world_->tick();
      ++nextTick_;
    }
  }
  if (options_.controlOnly) {
    ctx_.skip();
    std::fill(qL_, qL_ + wa::kQ, 0.0f);
    std::fill(qR_, qR_ + wa::kQ, 0.0f);
  } else {
    ctx_.render(qL_, qR_);
  }
  qPos_ = 0;
  publish();
}

void Engine::render(float* out, int frames) {
  ScopedFlushDenormals ftz;
  const auto t0 = std::chrono::steady_clock::now();
  int64_t clamped = 0, nonfinite = 0;
  int done = 0;
  while (done < frames) {
    if (qPos_ == wa::kQ) renderQuantum();
    const int n = std::min(wa::kQ - qPos_, frames - done);
    for (int i = 0; i < n; ++i) {
      duck_ += (duckTarget_ - duck_) * duckCoef_;
      float l = qL_[qPos_ + i] * duck_, r = qR_[qPos_ + i] * duck_;
      // Safety only: the tests require these counters to stay at zero.
      if (!std::isfinite(l)) { l = 0; ++nonfinite; }
      if (!std::isfinite(r)) { r = 0; ++nonfinite; }
      if (l > 1 || l < -1) { l = l > 0 ? 1.0f : -1.0f; ++clamped; }
      if (r > 1 || r < -1) { r = r > 0 ? 1.0f : -1.0f; ++clamped; }
      out[2 * (done + i)] = l;
      out[2 * (done + i) + 1] = r;
    }
    qPos_ += n;
    done += n;
  }
  const double ms = std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - t0).count();
  callbacks_.fetch_add(1, std::memory_order_relaxed);
  frames_.fetch_add(frames, std::memory_order_relaxed);
  if (clamped) clamped_.fetch_add(clamped, std::memory_order_relaxed);
  if (nonfinite) nonfinite_.fetch_add(nonfinite, std::memory_order_relaxed);
  callbackFrames_.store(frames, std::memory_order_relaxed);
  atomicMax(maxCallbackMs_, ms);
  windowRenderMs_ += ms;
  windowFrames_ += frames;
  if (windowFrames_ >= static_cast<int64_t>(ctx_.sampleRate() / 10)) {
    const double load = windowRenderMs_ / (1000.0 * windowFrames_ / ctx_.sampleRate());
    atomicMax(loadMax_, load);
    const double avg = loadAvg_.load(std::memory_order_relaxed);
    loadAvg_.store(avg == 0 ? load : avg + (load - avg) * 0.05, std::memory_order_relaxed);
    windowRenderMs_ = 0;
    windowFrames_ = 0;
  }
}

void Engine::diagnostics(AltDiagnostics& d) const {
  d.callbacks = callbacks_.load();
  d.frames = frames_.load();
  d.xruns = xruns_.load();
  d.clamped_samples = clamped_.load();
  d.nonfinite_samples = nonfinite_.load();
  d.stolen_voices = stolen_.load();
  d.dropped_nodes = dropped_.load();
  d.leaked_voices = leaked_.load();
  d.max_callback_ms = maxCallbackMs_.load();
  d.load_avg = loadAvg_.load();
  d.load_max = loadMax_.load();
  d.output_latency_ms = latencyMs_.load();
  d.callback_frames = callbackFrames_.load();
  d.performance_mode = perfMode_.load();
}

}  // namespace alt
