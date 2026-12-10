// Worker thread for heavy jobs: the lo-fi instrument bank (built once at startup, ARCHITECTURE
// §4.3) and the impulse responses requested by the audio thread for regen().
// The audio thread only touches atomics; allocation and disposal happen here.
#pragma once

#include <atomic>
#include <memory>
#include <thread>

#include "core/rng.h"
#include "core/spsc.h"
#include "world/world.h"

namespace alt {

class WorkerJobs final : public JobRunner {
 public:
  WorkerJobs(double sampleRate, uint32_t noiseSeed);
  ~WorkerJobs() override;

  void requestImpulse(double seconds) override { request_.store(seconds, std::memory_order_release); }
  std::unique_ptr<wa::ConvolverKernel> takeKernel() override {
    return std::unique_ptr<wa::ConvolverKernel>(ready_.exchange(nullptr, std::memory_order_acq_rel));
  }
  void dispose(std::unique_ptr<wa::ConvolverKernel> old) override {
    wa::ConvolverKernel* p = old.release();
    if (p && !trash_.push(p)) leaked_.fetch_add(1);  // ring full: never happens in practice
  }
  const LofiBank* bank() override { return bank_.load(std::memory_order_acquire); }

 private:
  void loop();

  double sampleRate_;
  Rng noise_;
  std::unique_ptr<LofiBank> bankOwner_;
  std::atomic<const LofiBank*> bank_{nullptr};
  std::atomic<double> request_{-1};
  std::atomic<wa::ConvolverKernel*> ready_{nullptr};
  SpscRing<wa::ConvolverKernel*, 16> trash_;
  std::atomic<int> leaked_{0};
  std::atomic<bool> stop_{false};
  std::thread thread_;
};

}  // namespace alt
