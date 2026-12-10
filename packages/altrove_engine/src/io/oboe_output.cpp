// Oboe output: AAudio (OpenSL ES fallback), float stereo, power-saving mode, usage Media.
// The stream is reopened automatically after a disconnect (headphones, Bluetooth).
#include "output.h"

#if defined(ALTROVE_WITH_OBOE)

#include <oboe/Oboe.h>

#include <atomic>
#include <mutex>
#include <thread>

#include "engine/engine.h"

namespace alt {

namespace {

class OboeOutput final : public AudioOutput, public oboe::AudioStreamDataCallback, public oboe::AudioStreamErrorCallback {
 public:
  double open(double preferredSampleRate) override {
    std::lock_guard<std::mutex> lock(mutex_);
    preferred_ = preferredSampleRate;
    return openLocked();
  }

  void attach(Engine* engine) override {
    engine_.store(engine);
    if (engine) engine->setPerformanceMode(perfMode_);
  }

  bool start() override {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!stream_ && openLocked() <= 0) return false;
    wantRunning_ = true;
    const bool ok = stream_->requestStart() == oboe::Result::OK;
    if (Engine* e = engine_.load()) e->setRunning(ok);
    return ok;
  }

  void stop() override {
    std::lock_guard<std::mutex> lock(mutex_);
    wantRunning_ = false;
    if (stream_) stream_->requestStop();
    if (Engine* e = engine_.load()) e->setRunning(false);
  }

  void close() override {
    std::lock_guard<std::mutex> lock(mutex_);
    wantRunning_ = false;
    if (stream_) { stream_->stop(); stream_->close(); stream_.reset(); }
  }

  double latencyMs() override {
    std::lock_guard<std::mutex> lock(mutex_);
    if (!stream_) return -1;
    auto r = stream_->calculateLatencyMillis();
    return r ? r.value() : -1;
  }

  oboe::DataCallbackResult onAudioReady(oboe::AudioStream* s, void* data, int32_t frames) override {
    Engine* e = engine_.load(std::memory_order_acquire);
    float* out = static_cast<float*>(data);
    if (!e) {
      std::fill(out, out + 2 * frames, 0.0f);
      return oboe::DataCallbackResult::Continue;
    }
    e->render(out, frames);
    const int32_t xr = s->getXRunCount().value();
    if (xr > lastXruns_) { e->addXruns(xr - lastXruns_); lastXruns_ = xr; }
    return oboe::DataCallbackResult::Continue;
  }

  void onErrorAfterClose(oboe::AudioStream*, oboe::Result error) override {
    if (error != oboe::Result::ErrorDisconnected) return;
    // Route changed: reopen on another thread (never inside the callback), keep the same rate.
    std::thread([this] {
      std::lock_guard<std::mutex> lock(mutex_);
      stream_.reset();
      if (openLocked() > 0 && wantRunning_) {
        const bool ok = stream_->requestStart() == oboe::Result::OK;
        if (Engine* e = engine_.load()) e->setRunning(ok);
      }
    }).detach();
  }

 private:
  double openLocked() {
    oboe::AudioStreamBuilder b;
    b.setDirection(oboe::Direction::Output)
        ->setFormat(oboe::AudioFormat::Float)
        ->setChannelCount(oboe::ChannelCount::Stereo)
        ->setPerformanceMode(oboe::PerformanceMode::PowerSaving)
        ->setSharingMode(oboe::SharingMode::Shared)
        ->setUsage(oboe::Usage::Media)
        ->setContentType(oboe::ContentType::Music)
        ->setDataCallback(this)
        ->setErrorCallback(this);
    if (rate_ > 0) b.setSampleRate(static_cast<int32_t>(rate_))->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Medium);
    else if (preferred_ > 0) b.setSampleRate(static_cast<int32_t>(preferred_))->setSampleRateConversionQuality(oboe::SampleRateConversionQuality::Medium);
    std::shared_ptr<oboe::AudioStream> s;
    if (b.openStream(s) != oboe::Result::OK) return -1;
    stream_ = s;
    lastXruns_ = 0;
    if (rate_ <= 0) rate_ = s->getSampleRate();
    perfMode_ = s->getPerformanceMode() == oboe::PerformanceMode::PowerSaving ? 1
                : s->getPerformanceMode() == oboe::PerformanceMode::LowLatency ? 2 : 0;
    if (Engine* e = engine_.load()) e->setPerformanceMode(perfMode_);
    return rate_;
  }

  std::mutex mutex_;
  std::shared_ptr<oboe::AudioStream> stream_;
  std::atomic<Engine*> engine_{nullptr};
  double preferred_ = 0;
  double rate_ = 0;
  bool wantRunning_ = false;
  int32_t lastXruns_ = 0;
  int perfMode_ = 0;
};

}  // namespace

std::unique_ptr<AudioOutput> makePlatformOutput() { return std::make_unique<OboeOutput>(); }

}  // namespace alt

#else

namespace alt {
std::unique_ptr<AudioOutput> makePlatformOutput() { return nullptr; }
}  // namespace alt

#endif
