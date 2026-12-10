// C API implementation: a process-wide engine instance driven from Dart.
#include <memory>
#include <mutex>
#include <cstring>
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
  if (gEngine) return ALT_ATTACHED;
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

int32_t alt_load_state(const char* json_utf8, const uint32_t* seed_hashes) {
  std::lock_guard<std::mutex> lock(gMutex);
  if (!gEngine || gStarted || !seed_hashes) return ALT_ERR_STATE;
  gEngine->loadState(json_utf8 ? json_utf8 : "", seed_hashes);
  return ALT_OK;
}

int32_t alt_state_json(char* out, int32_t cap) {
  alt::Engine* e = gEngine.get();
  if (!e) return ALT_ERR_STATE;
  const std::string j = e->stateJson();
  const int32_t n = static_cast<int32_t>(j.size());
  if (!out || cap <= n) return -(n + 1);
  std::memcpy(out, j.data(), j.size());
  out[n] = 0;
  return n;
}

int32_t alt_events(AltEvent* out, int32_t cap, uint64_t* cursor) {
  alt::Engine* e = gEngine.get();
  if (!e || !out || !cursor) return 0;
  return e->readEvents(out, cap, cursor);
}

int32_t alt_start(void) {
  std::lock_guard<std::mutex> lock(gMutex);
  if (!gEngine) return ALT_ERR_STATE;
  if (gStarted) return ALT_OK;
  if (!gEngine->loaded()) {  // no state given: the reference's defaults
    uint32_t h[alt::ref::kEnvCount] = {};
    gEngine->loadState("", h);
  }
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

int32_t alt_sizeof(int32_t which) {
  switch (which) {
    case 0: return static_cast<int32_t>(sizeof(AltCommand));
    case 1: return static_cast<int32_t>(sizeof(AltEvent));
    case 2: return static_cast<int32_t>(sizeof(AltSnapshot));
    case 3: return static_cast<int32_t>(sizeof(AltDiagnostics));
    default: return -1;
  }
}

int32_t alt_render_offline(float* interleaved_stereo, int32_t frames) {
  std::lock_guard<std::mutex> lock(gMutex);
  if (!gEngine || gStarted) return ALT_ERR_STATE;
  gEngine->render(interleaved_stereo, frames);
  return ALT_OK;
}

}  // extern "C"
