// The generative world: a line-by-line port of the reference's control logic (tick(), apply(),
// dream(), initAudio(), cards, glides, session arc) running on the audio thread, one tick every
// 0.1 s of audio time (ARCHITECTURE §3.1, §5).
//
// Porting rules (ARCHITECTURE §6): every Math.random() is dice_() in the same order as the
// reference, never two dice calls in one expression; noise buffers use their own stream.
#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "bridge/altrove_engine.h"
#include "core/rng.h"
#include "gen/ref_tables.h"
#include "wa/context.h"
#include "world/lofi_bank.h"
#include "world/state.h"

namespace alt {

// Receives the calls of the player functions (tests compare them with the reference's).
struct TraceSink {
  virtual ~TraceSink() = default;
  virtual void call(int64_t tick, const char* fn, const double* args, int n) = 0;
};

struct EventSink {
  virtual ~EventSink() = default;
  virtual void push(const AltEvent& e) = 0;
};

// Heavy jobs off the audio thread. Synchronous when no worker is given.
struct JobRunner {
  virtual ~JobRunner() = default;
  // Builds an impulse response of `seconds` and its convolver kernel.
  virtual void requestImpulse(double seconds) = 0;
  // A finished kernel, or nullptr. The old kernel handed back is disposed off the audio thread.
  virtual std::unique_ptr<wa::ConvolverKernel> takeKernel() = 0;
  virtual void dispose(std::unique_ptr<wa::ConvolverKernel> old) = 0;
  // The lo-fi instrument bank, once built (built at startup; nullptr while building).
  virtual const LofiBank* bank() = 0;
};

// The solaris mimoid of a tick (im in playSol, L563).
struct Mimo { double dl; int step; int o; };

// One entry of V (L276): a loop of the terminal/sea/solaris/garden.
struct Orb {
  double period = 0, pos = 0, note = 0, pan = 0;
  bool bell = false;
  double bx = 0, bp = 0, sr = 1;
  int deg = 0, oct = 0;
  bool muted = false;
};

class World {
 public:
  World(wa::Context& ctx, uint32_t diceSeed, uint32_t noiseSeed = 0xA17E0001u);
  ~World();

  void setEvents(EventSink* s) { events_ = s; }
  void setTrace(TraceSink* t) { trace_ = t; }
  void setJobs(JobRunner* j) { jobs_ = j; }
  // Tests: a bank built synchronously (the harness' start({bank:true})).
  void setBank(const LofiBank* b) { fixedBank_ = b; }

  // Not real-time: loads S, dreams, builds the audio graph (initAudio), retune(), apply().
  void load(const State& s, const uint32_t seedHashes[ref::kEnvCount]);
  bool loaded() const { return built_; }

  // Audio thread.
  void tick();                         // the reference's tick(), every 0.1 s of audio time
  void command(const AltCommand& c);   // UI input (the reference's event listeners)

  // Read on the audio thread to publish snapshots.
  const State& state() const { return S_; }
  int stateVersion() const { return stateVersion_; }
  void fillSnapshot(AltSnapshot& s) const;
  int64_t tickIndex() const { return k_; }
  // Tests: the composer's section, fill and bar (ARCHITECTURE §5.4 invariants).
  struct LofiProbe { int sec, fill, bar; double next; };
  LofiProbe lofiProbe() const { return {lo_.hasSec ? lo_.sec.type : -1, lo_.fill, lo_.bar, lo_.next}; }
  // Offline tools: the noise stream where the reference would build its bank (right after initAudio).
  Rng noiseStream() const { return noise_; }

 private:
  // --- reference functions ---
  void dream();
  void initAudio();
  void retune();
  void apply();
  void regen(double L);
  void toggle();
  void switchEnv(int env);
  void card();
  void glide(int env, int key, double b, double dur);
  double arcVal() const;
  double speed() const;
  double clk() const;
  double pickNote(Rng& r, const ref::Mode& m);
  double pickNoteDice(const ref::Mode& m);
  const ref::Mode& mode() const { return ref::kEnvs[S_.env].modes[modeIndex_]; }
  int modeRoot() const;
  int tonicBass() const { return 46 + (((lo_.key - 46) % 12) + 12) % 12 - 12; }
  void poke();

  // terminal voices
  void playTerm(int i, double t);
  void softVoice(double fr, double t, double lvl, double det, wa::StereoPannerNode& out, double outPan, bool deep);
  void bell(double fr, double t, double lvl, wa::StereoPannerNode& out, double outPan);
  void drop(double t, wa::Node* out);
  wa::StereoPannerNode& panner(double v);
  wa::BufferSourceNode& src(double rate);
  wa::GainNode& g(double v);
  wa::BiquadNode& f(wa::BiquadType t, double fr);
  wa::BiquadNode& f(wa::BiquadType t, double fr, double q);
  wa::OscillatorNode& osc(wa::OscType t, double fr);
  wa::BufferSourceNode& noiseSrc();

  // sea (L420-L463)
  void playSea(int i, double t);
  void seaWave(double t, double D, double size);
  void lap(double t);

  // the strange loop (L466-L485)
  void escRetune();
  void modeStep(int dir);
  void buildEsc(Rng& r);
  int escMidi(int d) const;
  void metaStep(double meta, int dir);
  void escNote(double midi, double t, double lvl, double w, bool fig);
  void shepNote(int sd);
  void tickEscher(double now, double dt);

  // the moss garden (L488-L515)
  void gardenPad(int i, double t);
  void kotoNote(double midi, double t, double bend, wa::StereoPannerNode& pan, double panV);
  void kotoPhrase(double t);
  void shishi(double t, double pitch);
  void drip(double t);
  void rake(double t);
  void rustle(double t);
  void tickGarden(double now, double dt);

  // the patient circle (L518-L539)
  void buildRings(Rng& r);
  int kOf(int i) const;
  bool isHit(int i, int s) const;
  double harmFreq(int h) const;
  void mallet(double fr, double t, double lvl, double pan);
  void whoosh();
  void tickMandala(double now, double dt);

  // the thinking ocean (L542-L586)
  int solMidi(int deg, int oct, bool blue) const;
  bool isBlue();
  void solNote(double midi, double t, wa::StereoPannerNode& pan, double panV, double lvl, bool blue);
  void boom(double t, double lvl);
  void playSol(int i, double t, const Mimo* im);
  void respond(double t);
  void guestPlan();
  void guestVoice(double t);
  void symPlay(const int* seq, int n, double t);
  void tickSolaris(double now, double dt);

  // lo-fi (L589-L818)
  void buildLofi(Rng& r);
  void loMutate();
  void nextSection(double t, double d, double sd);
  void loStep();
  void loMel(double t, double sd, double d);
  void loTick(double dt);
  void rh(int m, double t, double dur, double vel, double att, double amp = 1);
  void loBass(int m, double t, double dur, double v, double att);
  void loLead(int m, double t, double dur, double v, double att, double pan);
  void loKick(double t, double v, double soft);
  void loSnare(double t, double v, double m);
  void loHat(double t, double v);
  void pop(double t, double v);
  struct Played { wa::BufferSourceNode* s; double stop; };
  Played pb(const wa::AudioBuffer* buf, double t, double rate, double gain, wa::Node& out, double att, double end, double rel);
  wa::StereoPannerNode& lPan(double v, wa::Node& out);
  const LofiBank* bank();
  int chRoot(const ref::Chord& ch) const;
  int chNotes(const ref::Chord& ch, double d, int* out) const;
  int voiceLead(const int* ns, int n, int* out);
  int melMidi(int deg) const;
  int snap(int m, const ref::Chord& ch) const;
  double hatV(int h, int s);

  double P(int key) const { return S_.e[S_.env].p[key]; }
  double dice() { return dice_(); }
  void emit(int type, int env, int a = 0, int b = 0, double x = 0, double y = 0);
  void emitAt(double time, int type, int a, int b, double x = 0, double y = 0, double z = 0, double w = 0, double u = 0);
  void traceCall(const char* fn, std::initializer_list<double> args);
  void changed() { ++stateVersion_; }
  void addTimer(double ms, int kind, double arg);
  void runTimers();

  wa::Context& c_;
  Rng dice_, noise_;
  EventSink* events_ = nullptr;
  TraceSink* trace_ = nullptr;
  JobRunner* jobs_ = nullptr;
  const LofiBank* fixedBank_ = nullptr;

  State S_;
  uint32_t seedHash_[ref::kEnvCount] = {};
  int stateVersion_ = 0;
  bool built_ = false;

  // runtime (L262-L268)
  int modeIndex_ = 0;
  int vEnv_ = -1;
  Orb V_[8];
  int vCount_ = 0;
  bool running_ = false, ended_ = false;
  double elapsed_ = 0, played_ = 0, nextCard_ = 120;
  double attn_ = 0.6, lastResp_ = -99, sunPhase_ = 0, nextGuest_ = 60, nextSym_ = 240;
  int guestN_ = 0;
  double nextWave_ = 0;
  struct Glide { int env, key; double a, b, t0, dur; };
  std::vector<Glide> glides_;
  double applyAcc_ = 0;
  double now_ = 0, last_ = 0;  // performance.now()/1000 of the tick clock
  int64_t k_ = 0;              // tick index

  // garden
  struct Bam { double base, ph, pitch; };
  Bam bam_[2] = {{21, .3, 760}, {34, .7, 640}};
  double mossT_ = 0;
  double leafT0_[8] = {};
  int leafCount_ = 0;

  // mandala
  struct Ring { int M; double d; int rot; double ang0, stepBase; int hs[4]; int hn; double pan; int step; double next; bool muted; };
  Ring rings_[6] = {};
  int ringCount_ = 0;
  double growT_ = 0, blowStart_ = 0;
  int mRevealed_ = 1;

  // escher
  struct Esc { int pcs[7]; int mi; int motif[8]; int step; double next; int cyc; int sd; double shepNext, shT, w; };
  Esc esc_ = {{0, 2, 4, 6, 7, 9, 11}, 0, {0, 2, 4, -1, 3, 1, -1, 2}, 0, 0, 0, 0, 0, 0, .5};

  // solaris
  std::u16string guestSeed_;           // (p.seed||'ricordo').toLowerCase(), from Dart
  uint64_t guestLetters_ = 0;          // \p{L} per code point of guestSeed_, from Dart
  bool guestFromDart_ = false;
  struct GuestNote { int deg, oct; double dur; };
  GuestNote guest_[9] = {};
  int guestLen_ = 0;
  double guestD_ = 0, guestTotal_ = 0;
  std::u16string guestWord_;

  // lo-fi (`lo`, L268)
  struct Note { int s, deg; double imp; int dur, rank; };
  struct Motif { Note n[12]; int len = 0; };
  struct Section { int type, st, len, nx, pg; };
  struct Lo {
    bool hasSec = false;
    Section sec{};
    Motif mot[6];  // indexed by ref::Mel (kMelA..kMelC); [0] unused
    const ref::Chord* progs[3] = {};  // A, B, C
    ref::Chord simple[3][2] = {};
    int cur = -1;   // lo.cur as a motif index, -1 null
    int fill = 0;   // 0 none, 1 roll, 2 stop, 3 push
    bool reset = false, force = false;
    int nextRoot = 46;
    Rng srng{0};
    bool hasPv = false;
    int pv[6] = {};
    int pvN = 0;
    double next = 0;
    int step = 0, bar = 0, ci = 0, cStart = 0;
    int kind = -1;  // 0 full, 1 simple, 2 one; -1 ''
    bool hasChord = false;
    ref::Chord chord{};
    int hr = 1, mStep = 0, aug = 1;
    int key = 53;
    bool minor = false;
    int scale[5] = {0, 2, 4, 7, 9};
    int stable[3] = {0, 2, 3};
    int melBase = 65;
    ref::Chord tonic{0, ref::kQMaj9};
    int dB = ref::kDpB, hrB = 1;
    bool hold = false;
    double bT0 = 0, bDur = 0, bA = 0;
  } lo_;
  double stAcc_ = 0;

  struct Timer { double atMs; int kind; double arg; };
  std::vector<Timer> timers_;
  double pendingRegenL_ = -1;  // a regen waiting for its impulse response
  bool regenSwapDue_ = false;

  // The static graph `A` (L299-L358).
  struct Graph {
    wa::GainNode *bus, *dry, *revIn, *wet, *echoFb, *tapeIn, *arc, *master, *echoIn, *wowG, *flutG;
    wa::ConvolverNode* conv;
    wa::DelayNode *echo, *tape;
    wa::BiquadNode *eLp, *tapeLp, *fog;
    wa::WaveShaperNode* shaper;
    double drive = -1, irLen = 0;
    std::shared_ptr<wa::AudioBuffer> noise;
    wa::GainNode *envT, *envM, *rainG, *drops, *humG, *rumbleG, *lapBus, *envE, *envG, *gRainG, *streamG;
    wa::GainNode *envD, *mdLvl, *envS, *plasmaG, *iceG, *windG, *hissG;
    struct MdOsc { wa::OscillatorNode* o; int h; };
    std::vector<MdOsc> mdO;
    wa::BiquadNode* dLp;
    wa::GainNode *sawG, *sinG, *subG, *hiG;
    struct DOsc { wa::OscillatorNode* o; int m; int s; };
    std::vector<DOsc> dO;
    wa::GainNode *envL, *lIn, *lLvl, *lRevG, *lDrum, *lMus, *lAir, *lRh, *trL, *trR, *trD, *lBs, *vinG, *lRainG, *lBreathN, *lSubG;
    wa::BiquadNode *lLp, *secLp, *lBreathF;
    wa::OscillatorNode *trO, *lSub;
  } A_{};

  std::vector<float> curveScratch_;
};

}  // namespace alt
