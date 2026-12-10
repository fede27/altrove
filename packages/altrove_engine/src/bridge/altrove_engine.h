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
  ALT_ATTACHED = 1,       // alt_create: the engine already exists in this process (a new Flutter
                          // engine after the activity was recreated); it keeps its state and sound
  ALT_ERR_STATE = -1,     // wrong lifecycle state (not created / already created)
  ALT_ERR_OUTPUT = -2,    // the audio output could not be opened
  ALT_ERR_QUEUE_FULL = -3,
};

// Command types (Dart -> engine). env/key indices follow gen/ref_tables.h.
enum {
  ALT_CMD_TEST_TONE = 1,    // a: 0 off, 1 on — a quiet sine pad to check the output path
  ALT_CMD_MASTER = 2,       // (unused, kept for compatibility)
  ALT_CMD_DUCK = 3,         // value: duck gain (audio focus "can duck"), ramped over 0.3 s
  ALT_CMD_PLAY = 10,        // a: 1 play, 0 pause (toggle() when the state differs)
  ALT_CMD_SET_PARAM = 11,   // a: env, b: key, value (slider input, L924; the axis, L919)
  ALT_CMD_SET_AGE = 12,     // value (L920)
  ALT_CMD_SET_VOLUME = 13,  // value (L921)
  ALT_CMD_SET_AGING = 14,   // a: 0/1 (L925)
  ALT_CMD_SET_DRIFT = 15,   // a: 0/1 (L926)
  ALT_CMD_SET_SESSION = 16, // a: minutes, 0 endless (L929)
  ALT_CMD_SET_DESC = 17,    // a: minutes, 0 stopped (L932)
  ALT_CMD_SET_SEED = 18,    // a: env, time: hash of the normalised seed, text: raw seed (L927)
  ALT_CMD_PRESET = 19,      // a: preset index in the current env (L930)
  ALT_CMD_MUTE_VOICE = 20,  // a: voice index (scene tap, L1218)
  ALT_CMD_SWITCH_ENV = 21,  // a: env (L911)
  ALT_CMD_POKE = 22,        // any interaction (L936)
  ALT_CMD_SET_CYCLE = 23,   // a: 0/1, Solaris (L923)
  ALT_CMD_LOFI_HOLD = 24,   // scene tap in lo-fi: pause or resume the descent (L1211)
  ALT_CMD_ESCHER_FLIP = 25, // tap on the impossible figure (L1212)
  ALT_CMD_MUTE_RING = 26,   // a: ring index, mandala (L1213)
  ALT_CMD_BLOW = 27,        // "Soffia via il mandala" (L933)
  ALT_CMD_SET_GUEST = 28,   // text: (P.seed||'ricordo').toLowerCase() of Solaris as JS computes it;
                            // a | b<<32: which code points are \p{L} (guestPlan, L572)
};

// Events (engine -> Dart), timestamped in audio time (seconds).
enum {
  ALT_EV_FLASH = 1,         // a: voice index (v.flash = 1)
  ALT_EV_CARD = 2,          // env, a: card index, b: +1 rises / -1 falls / 0 a note changes
  ALT_EV_SESSION_END = 3,   // env
  ALT_EV_DREAM = 4,         // env, a: mode index
  ALT_EV_PRESET = 5,        // env, a: preset index (toast with its name)
  ALT_EV_WAVE = 6,          // sea wave (L861): x D, y size
  ALT_EV_MIMOID = 7,        // solaris (L828, L858-L859): a kind 0 mimo 1 sym 2 guest, time t0, x, y p, z dur, w seed
  ALT_EV_STEP = 8,          // escher eq2 (L834-L835): time t, a col, b canon, x midi of the row
  ALT_EV_RING = 9,          // mandala evq (L849): time t, a ring, b step, x hit
  ALT_EV_LOFI = 10,         // lo.vq (L750, L766): time t, a 0 kick 1 chord 2 hat, x v
  ALT_EV_DRIP = 11,         // garden (L843): x angle, y radius
  ALT_EV_LEAF = 12,         // garden (L845): x x0, y y0, z rot, w size, u colour
  ALT_EV_BAM = 13,          // garden shishi-odoshi tips over (L842): a index
  ALT_EV_GUEST = 14,        // solaris memory returns (L858): a 0 intact 1 different 2 unrecognisable; word in the snapshot
  ALT_EV_HOLD = 15,         // lo-fi descent paused/resumed: a hold
  ALT_EV_FLIP = 16,         // escher stair turned
  ALT_EV_RING_MUTE = 17,    // a ring, b muted
  ALT_EV_BLOW = 18,         // the sand starts blowing away
  ALT_EV_BLOW_DONE = 19,    // 5 s later: grains and growth reset (ARCHITECTURE §5.3)
  ALT_EV_OCEAN = 20,        // the ocean notices you (L936)
};

typedef struct AltEvent {
  int32_t type;
  int32_t env;
  int32_t a;
  int32_t b;
  double time;
  double x;
  double y;
  double z;
  double w;
  double u;
} AltEvent;

typedef struct AltCommand {
  int32_t type;
  int32_t a;
  int32_t b;
  double value;
  double time;
  int32_t text_len;        // UTF-16 code units in text
  uint16_t text[64];
} AltCommand;

#define ALT_MAX_ORBS 8
#define ALT_KEY_COUNT 25
#define ALT_MAX_RINGS 6

typedef struct AltSnapshot {
  double engine_time;      // seconds of audio rendered (AudioContext.currentTime)
  int64_t engine_frame;
  int64_t monotonic_ns;    // CLOCK_MONOTONIC when engine_time was published
  double sample_rate;
  int32_t running;         // output stream running
  int32_t active_voices;
  int32_t active_nodes;
  int32_t state_version;   // increments whenever S changes (Dart persists it)
  // --- the world (reference globals) ---
  int32_t env;
  int32_t playing;         // `running` in the reference
  int32_t ended;
  int32_t mode_index;
  double world_now;        // performance.now()/1000 of the last tick (tick clock)
  double world_audio_time; // audio time of the last tick
  double elapsed;
  double played;
  double speed;            // speed() of the current env
  double vol;
  double age;
  int32_t aging;
  int32_t drift;
  int32_t session;
  int32_t desc;
  int32_t cycle;
  int32_t orb_count;
  double params[ALT_KEY_COUNT];    // S.e[env] numeric params, by key index
  double orb_pos[ALT_MAX_ORBS];
  double orb_period[ALT_MAX_ORBS];
  double orb_note[ALT_MAX_ORBS];
  double orb_pan[ALT_MAX_ORBS];
  double orb_bx[ALT_MAX_ORBS];
  double orb_bp[ALT_MAX_ORBS];
  int32_t orb_muted[ALT_MAX_ORBS];
  int32_t orb_bell[ALT_MAX_ORBS];
  double orb_sr[ALT_MAX_ORBS];     // garden stone size
  double clk;                      // clk() (L523): audio time while playing, else the tick clock
  double attn;                     // solaris attention
  // escher
  double esc_w;
  double esc_sht;
  int32_t esc_sd;
  int32_t esc_pc;                  // pitch class of the tonic (NN index)
  int32_t esc_mode;                // MODEN index
  int32_t esc_pcs[7];
  // mandala
  int32_t ring_count;
  int32_t ring_m[ALT_MAX_RINGS];
  int32_t ring_rot[ALT_MAX_RINGS];
  double ring_ang0[ALT_MAX_RINGS];
  double ring_d[ALT_MAX_RINGS];
  double ring_step_base[ALT_MAX_RINGS];
  int32_t ring_muted[ALT_MAX_RINGS];
  int32_t m_revealed;
  double grow_t;
  double blow_start;
  // garden
  double bam_ph[2];
  double moss_t;
  // lo-fi
  double lo_bt0;
  double lo_bdur;
  double lo_ba;
  int32_t lo_hold;
  int32_t lo_sec;                  // section type while playing (ref::Sec), -1 none
  int32_t lo_bank_ready;
  // solaris: the last returning memory (deformWord), UTF-16
  int32_t guest_word_len;
  uint16_t guest_word[48];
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
// Then call alt_load_state once, before alt_start.
// cache_dir: writable directory for the instrument bank cache (may be empty).
ALT_EXPORT int32_t alt_create(double preferred_sample_rate, const char* cache_dir);
ALT_EXPORT void alt_destroy(void);
// Loads S from its JSON ('tdn-v2', merged with the defaults like take()), dreams and builds the
// audio graph. seed_hashes: hash() of each env's normalised seed, in env order (7 values).
ALT_EXPORT int32_t alt_load_state(const char* json_utf8, const uint32_t* seed_hashes);
// Writes S as JSON (UTF-8, NUL-terminated); returns the length or -needed if cap is too small.
ALT_EXPORT int32_t alt_state_json(char* out, int32_t cap);
// Copies events after *cursor (in order) and advances it; returns how many were copied.
ALT_EXPORT int32_t alt_events(AltEvent* out, int32_t cap, uint64_t* cursor);
ALT_EXPORT int32_t alt_start(void);  // opens and starts the device output
ALT_EXPORT int32_t alt_stop(void);
ALT_EXPORT double alt_sample_rate(void);

ALT_EXPORT int32_t alt_post(const AltCommand* command);
ALT_EXPORT void alt_snapshot(AltSnapshot* out);
ALT_EXPORT void alt_diagnostics(AltDiagnostics* out);

// sizeof of the shared structs (0 AltCommand, 1 AltEvent, 2 AltSnapshot, 3 AltDiagnostics), so the
// Dart bindings can check their layout.
ALT_EXPORT int32_t alt_sizeof(int32_t which);

// Renders frames without a device (tests, offline renders). Not allowed while the output runs.
ALT_EXPORT int32_t alt_render_offline(float* interleaved_stereo, int32_t frames);

#ifdef __cplusplus
}
#endif

#endif  // ALTROVE_ENGINE_H_
