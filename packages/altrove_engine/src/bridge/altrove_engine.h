// C API of libaltrove, called from Dart through dart:ffi (see docs/ARCHITECTURE.md §7).
// All functions are safe to call from the Dart main isolate; none of them blocks on the
// audio thread. Commands are queued and applied by the audio thread at the next quantum.
#ifndef ALTROVE_ENGINE_H_
#define ALTROVE_ENGINE_H_

#include <stdint.h>

#if defined(_WIN32)
#define ALT_EXPORT __declspec(dllexport)
#else
#define ALT_EXPORT __attribute__((visibility("default"))) __attribute__((used))
#endif

#ifdef __cplusplus
extern "C" {
#endif

enum {
  ALT_OK = 0,
  ALT_ERR_STATE = -1,     // wrong lifecycle state (not created / already created)
  ALT_ERR_OUTPUT = -2,    // the audio output could not be opened
  ALT_ERR_QUEUE_FULL = -3,
};

// Command types (Dart -> engine). Phase 2 only carries engine-level commands; the generative
// world adds its own in phase 3.
enum {
  ALT_CMD_TEST_TONE = 1,  // a: 0 off, 1 on — a quiet sine pad to check the output path
  ALT_CMD_MASTER = 2,     // value: master gain
  ALT_CMD_DUCK = 3,       // value: duck gain (audio focus "can duck"), ramped over 0.3 s
};

typedef struct AltCommand {
  int32_t type;
  int32_t a;
  int32_t b;
  float value;
  double time;
  int32_t text_len;        // UTF-16 code units in text
  uint16_t text[64];
} AltCommand;

typedef struct AltSnapshot {
  double engine_time;      // seconds of audio rendered (AudioContext.currentTime)
  int64_t engine_frame;
  int64_t monotonic_ns;    // CLOCK_MONOTONIC when engine_time was published
  double sample_rate;
  int32_t running;         // output stream running
  int32_t active_voices;
  int32_t active_nodes;
  int32_t reserved;
} AltSnapshot;

typedef struct AltDiagnostics {
  int64_t callbacks;
  int64_t frames;
  int64_t xruns;               // reported by the output (Oboe)
  int64_t clamped_samples;     // |x| > 1 before the safety clamp (must stay 0)
  int64_t nonfinite_samples;   // NaN/Inf replaced by 0 (must stay 0)
  int64_t stolen_voices;
  int64_t dropped_nodes;
  int64_t leaked_voices;
  double max_callback_ms;      // longest render time of a callback
  double load_avg;             // mean render time / callback duration (0..1)
  double load_max;
  double output_latency_ms;    // from output timestamps, -1 if unknown
  int32_t callback_frames;     // last callback size
  int32_t performance_mode;    // 0 none, 1 power saving, 2 low latency
} AltDiagnostics;

// Creates the engine. preferred_sample_rate <= 0 uses the device's native rate.
// cache_dir: writable directory for the instrument bank cache (may be empty).
ALT_EXPORT int32_t alt_create(double preferred_sample_rate, const char* cache_dir);
ALT_EXPORT void alt_destroy(void);
ALT_EXPORT int32_t alt_start(void);  // opens and starts the device output
ALT_EXPORT int32_t alt_stop(void);
ALT_EXPORT double alt_sample_rate(void);

ALT_EXPORT int32_t alt_post(const AltCommand* command);
ALT_EXPORT void alt_snapshot(AltSnapshot* out);
ALT_EXPORT void alt_diagnostics(AltDiagnostics* out);

// Renders frames without a device (tests, offline renders). Not allowed while the output runs.
ALT_EXPORT int32_t alt_render_offline(float* interleaved_stereo, int32_t frames);

#ifdef __cplusplus
}
#endif

#endif  // ALTROVE_ENGINE_H_
