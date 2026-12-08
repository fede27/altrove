// C API implementation: a process-wide engine instance driven from Dart.
#include <memory>
#include <mutex>
#include <string>

#include "altrove_engine.h"
#include "engine/engine.h"
#include "io/output.h"

namespace {
std::mutex gMutex;  // lifecycle calls only (never taken by the audio thread)
std::unique_ptr<alt::AudioOutput> gOutput;
std::unique_ptr<alt::Engine> gEngine;
std::string gCacheDir;
bool gStarted = false;
}  // namespace

extern "C" {

int32_t alt_create(double preferred_sample_rate, const char* cache_dir) {
  std::lock_guard<std::mutex> lock(gMutex);
  if (gEngine) return ALT_ERR_STATE;
  gCacheDir = cache_dir ? cache_dir : "";
  double rate = preferred_sample_rate > 0 ? preferred_sample_rate : 48000;
  gOutput = alt::makePlatformOutput();
  if (gOutput) {
    const double device = gOutput->open(preferred_sample_rate);
    if (device <= 0) { gOutput.reset(); return ALT_ERR_OUTPUT; }
    rate = device;
  }
  gEngine = std::make_unique<alt::Engine>(rate);
  if (gOutput) gOutput->attach(gEngine.get());
  return ALT_OK;
}

void alt_destroy(void) {
  std::lock_guard<std::mutex> lock(gMutex);
  if (gOutput) { gOutput->close(); gOutput.reset(); }
  gEngine.reset();
  gStarted = false;
}

int32_t alt_start(void) {
  std::lock_guard<std::mutex> lock(gMutex);
  if (!gEngine) return ALT_ERR_STATE;
  if (!gOutput) return ALT_ERR_OUTPUT;
  if (!gOutput->start()) return ALT_ERR_OUTPUT;
  gStarted = true;
  return ALT_OK;
}

int32_t alt_stop(void) {
  std::lock_guard<std::mutex> lock(gMutex);
  if (!gEngine) return ALT_ERR_STATE;
  if (gOutput) gOutput->stop();
  gStarted = false;
  return ALT_OK;
}

double alt_sample_rate(void) {
  std::lock_guard<std::mutex> lock(gMutex);
  return gEngine ? gEngine->sampleRate() : 0;
}

int32_t alt_post(const AltCommand* command) {
  alt::Engine* e = gEngine.get();
  if (!e || !command) return ALT_ERR_STATE;
  return e->post(*command) ? ALT_OK : ALT_ERR_QUEUE_FULL;
}

void alt_snapshot(AltSnapshot* out) {
  if (!out) return;
  alt::Engine* e = gEngine.get();
  *out = e ? e->snapshot() : AltSnapshot{};
}

void alt_diagnostics(AltDiagnostics* out) {
  if (!out) return;
  std::lock_guard<std::mutex> lock(gMutex);
  *out = AltDiagnostics{};
  if (!gEngine) return;
  gEngine->diagnostics(*out);
  if (gOutput) out->output_latency_ms = gOutput->latencyMs();
}

int32_t alt_render_offline(float* interleaved_stereo, int32_t frames) {
  std::lock_guard<std::mutex> lock(gMutex);
  if (!gEngine || gStarted) return ALT_ERR_STATE;
  gEngine->render(interleaved_stereo, frames);
  return ALT_OK;
}

}  // extern "C"
