#include "worker.h"

#include <chrono>

#include "world/impulse.h"

namespace alt {

WorkerJobs::WorkerJobs(double sampleRate, uint32_t noiseSeed) : sampleRate_(sampleRate), noise_(noiseSeed) {
  thread_ = std::thread([this] { loop(); });
}

WorkerJobs::~WorkerJobs() {
  stop_.store(true);
  if (thread_.joinable()) thread_.join();
  delete ready_.exchange(nullptr);
  wa::ConvolverKernel* p;
  while (trash_.pop(p)) delete p;
}

void WorkerJobs::loop() {
  {
    Rng bankNoise(0xBA4C0001u);  // a dedicated stream with a fixed seed: the bank is deterministic
    bankOwner_ = LofiBank::build(bankNoise);
    bank_.store(bankOwner_.get(), std::memory_order_release);
  }
  while (!stop_.load(std::memory_order_acquire)) {
    wa::ConvolverKernel* p;
    while (trash_.pop(p)) delete p;
    const double seconds = request_.exchange(-1, std::memory_order_acq_rel);
    if (seconds > 0) {
      auto ir = makeImpulse(sampleRate_, seconds, noise_);
      auto k = wa::ConvolverKernel::fromBuffer(*ir, true);
      delete ready_.exchange(k.release(), std::memory_order_acq_rel);  // a newer one replaces an unused one
    }
    std::this_thread::sleep_for(std::chrono::milliseconds(20));
  }
}

}  // namespace alt
