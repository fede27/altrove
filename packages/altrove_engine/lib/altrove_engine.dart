/// Dart side of the native engine: lifecycle, state, commands, snapshots, events, diagnostics.
///
/// The engine runs on its own audio thread; nothing here waits for it. Calls are cheap and
/// safe from the main isolate (ARCHITECTURE §7).
library;

import 'dart:convert';
import 'dart:ffi';
import 'dart:io';

import 'package:ffi/ffi.dart';

import 'src/bindings.dart';

export 'src/bindings.dart' show AltCmd, AltEv, altKeyCount, altMaxOrbs, altMaxRings;

/// One orbit of V (the reference's loops): what the scenes need to draw it.
class Orb {
  const Orb({required this.pos, required this.period, required this.note, required this.pan, required this.bx, required this.bp, required this.sr, required this.muted, required this.bell});
  final double pos, period, note, pan, bx, bp, sr;
  final bool muted, bell;
}

/// One ring of the patient circle (rings, L519).
class Ring {
  const Ring({required this.m, required this.rot, required this.ang0, required this.d, required this.stepBase, required this.muted});
  final int m, rot;
  final double ang0, d, stepBase;
  final bool muted;
}

class EngineSnapshot {
  EngineSnapshot._(AltSnapshot s)
      : engineTime = s.engineTime,
        engineFrame = s.engineFrame,
        monotonicNs = s.monotonicNs,
        sampleRate = s.sampleRate,
        outputRunning = s.running != 0,
        activeVoices = s.activeVoices,
        stateVersion = s.stateVersion,
        env = s.env,
        playing = s.playing != 0,
        ended = s.ended != 0,
        modeIndex = s.modeIndex,
        worldNow = s.worldNow,
        worldAudioTime = s.worldAudioTime,
        elapsed = s.elapsed,
        played = s.played,
        speed = s.speed,
        vol = s.vol,
        age = s.age,
        aging = s.aging != 0,
        drift = s.drift != 0,
        session = s.session,
        desc = s.desc,
        cycle = s.cycle != 0,
        params = List<double>.generate(altKeyCount, (i) => s.params[i], growable: false),
        orbs = List<Orb>.generate(
          s.orbCount.clamp(0, altMaxOrbs),
          (i) => Orb(
            pos: s.orbPos[i],
            period: s.orbPeriod[i],
            note: s.orbNote[i],
            pan: s.orbPan[i],
            bx: s.orbBx[i],
            bp: s.orbBp[i],
            sr: s.orbSr[i],
            muted: s.orbMuted[i] != 0,
            bell: s.orbBell[i] != 0,
          ),
          growable: false,
        ),
        clk = s.clk,
        attn = s.attn,
        escW = s.escW,
        escShT = s.escShT,
        escSd = s.escSd,
        escPc = s.escPc,
        escMode = s.escMode,
        escPcs = List<int>.generate(7, (i) => s.escPcs[i], growable: false),
        rings = List<Ring>.generate(
          s.ringCount.clamp(0, altMaxRings),
          (i) => Ring(m: s.ringM[i], rot: s.ringRot[i], ang0: s.ringAng0[i], d: s.ringD[i], stepBase: s.ringStepBase[i], muted: s.ringMuted[i] != 0),
          growable: false,
        ),
        mRevealed = s.mRevealed,
        growT = s.growT,
        blowStart = s.blowStart,
        bamPh = [s.bamPh[0], s.bamPh[1]],
        mossT = s.mossT,
        loBt0 = s.loBt0,
        loBdur = s.loBdur,
        loBa = s.loBa,
        loHold = s.loHold != 0,
        loSec = s.loSec,
        loBankReady = s.loBankReady != 0,
        guestWord = String.fromCharCodes([for (var i = 0; i < s.guestWordLen.clamp(0, 48); i++) s.guestWord[i]]);

  final double engineTime;
  final int engineFrame;
  final int monotonicNs;
  final double sampleRate;
  final bool outputRunning;
  final int activeVoices;
  final int stateVersion;
  final int env;
  final bool playing;
  final bool ended;
  final int modeIndex;
  final double worldNow;
  final double worldAudioTime;
  final double elapsed;
  final double played;
  final double speed;
  final double vol;
  final double age;
  final bool aging;
  final bool drift;
  final int session;
  final int desc;
  final bool cycle;
  final List<double> params;
  final List<Orb> orbs;
  final double clk, attn;
  final double escW, escShT;
  final int escSd, escPc, escMode;
  final List<int> escPcs;
  final List<Ring> rings;
  final int mRevealed;
  final double growT, blowStart;
  final List<double> bamPh;
  final double mossT;
  final double loBt0, loBdur, loBa;
  final bool loHold, loBankReady;
  final int loSec;
  final String guestWord;
}

class EngineEvent {
  const EngineEvent(this.type, this.env, this.a, this.b, this.time, this.x, this.y, [this.z = 0, this.w = 0, this.u = 0]);
  final int type, env, a, b;
  final double time, x, y, z, w, u;
}

class EngineDiagnostics {
  EngineDiagnostics._(AltDiagnostics d)
      : callbacks = d.callbacks,
        xruns = d.xruns,
        clampedSamples = d.clampedSamples,
        nonfiniteSamples = d.nonfiniteSamples,
        stolenVoices = d.stolenVoices,
        maxCallbackMs = d.maxCallbackMs,
        loadAvg = d.loadAvg,
        loadMax = d.loadMax,
        outputLatencyMs = d.outputLatencyMs,
        callbackFrames = d.callbackFrames,
        performanceMode = d.performanceMode;

  final int callbacks, xruns, clampedSamples, nonfiniteSamples, stolenVoices, callbackFrames, performanceMode;
  final double maxCallbackMs, loadAvg, loadMax, outputLatencyMs;
}

class EngineException implements Exception {
  EngineException(this.what, this.code);
  final String what;
  final int code;
  @override
  String toString() => 'EngineException($what: $code)';
}

class AltroveEngine {
  AltroveEngine._(this._b, this.attached);

  /// True when the native engine already existed in this process (the activity was recreated and
  /// this is a new Flutter engine): its state and sound carry on, so it must not be reloaded.
  final bool attached;

  static AltroveEngine? _instance;
  static const int _attachedCode = 1;  // ALT_ATTACHED

  /// Loads the native library and creates the engine (once per process).
  static AltroveEngine open({double preferredSampleRate = 0, String cacheDir = ''}) {
    final existing = _instance;
    if (existing != null) return existing;
    final lib = Platform.isAndroid ? DynamicLibrary.open('libaltrove_engine.so') : DynamicLibrary.process();
    final b = AltBindings(lib)..checkLayout();
    final dir = cacheDir.toNativeUtf8();
    try {
      final r = b.create(preferredSampleRate, dir.cast());
      if (r != 0 && r != _attachedCode) throw EngineException('alt_create', r);
      return _instance = AltroveEngine._(b, r == _attachedCode);
    } finally {
      malloc.free(dir);
    }
  }

  final AltBindings _b;
  final Pointer<AltCommand> _cmd = calloc<AltCommand>();
  final Pointer<AltSnapshot> _snap = calloc<AltSnapshot>();
  final Pointer<AltDiagnostics> _diag = calloc<AltDiagnostics>();
  static const int _eventCap = 256;
  final Pointer<AltEvent> _events = calloc<AltEvent>(_eventCap);
  final Pointer<Uint64> _cursor = calloc<Uint64>();

  double get sampleRate => _b.sampleRate();

  /// S from its persisted JSON (or empty for the defaults) and the hash of each env's seed.
  void loadState(String json, List<int> seedHashes) {
    final j = json.toNativeUtf8();
    final h = calloc<Uint32>(seedHashes.length);
    try {
      for (var i = 0; i < seedHashes.length; i++) {
        h[i] = seedHashes[i];
      }
      final r = _b.loadState(j.cast(), h);
      if (r != 0) throw EngineException('alt_load_state', r);
    } finally {
      malloc.free(j);
      calloc.free(h);
    }
  }

  /// S as JSON, for persistence ('tdn-v2').
  String stateJson() {
    var cap = 8192;
    for (;;) {
      final buf = calloc<Uint8>(cap);
      try {
        final n = _b.stateJson(buf.cast(), cap);
        if (n >= 0) return utf8.decode(buf.asTypedList(n));
        cap = -n + 16;
      } finally {
        calloc.free(buf);
      }
    }
  }

  void start() {
    final r = _b.start();
    if (r != 0) throw EngineException('alt_start', r);
  }

  void stop() => _b.stop();

  /// Queues a command for the audio thread. Returns false if the queue is full.
  bool command(int type, {int a = 0, int b = 0, double value = 0, double time = 0, String? text, List<int>? units}) {
    final c = _cmd.ref
      ..type = type
      ..a = a
      ..b = b
      ..value = value
      ..time = time
      ..textLen = 0;
    if (text != null || units != null) {
      final units0 = units ?? text!.codeUnits;
      final n = units0.length < 64 ? units0.length : 64;
      for (var i = 0; i < n; i++) {
        c.text[i] = units0[i];
      }
      c.textLen = n;
    }
    return _b.post(_cmd) == 0;
  }

  EngineSnapshot snapshot() {
    _b.snapshot(_snap);
    return EngineSnapshot._(_snap.ref);
  }

  /// Events since the last call (oldest first). Old ones may have been overwritten.
  List<EngineEvent> drainEvents() {
    final out = <EngineEvent>[];
    for (;;) {
      final n = _b.events(_events, _eventCap, _cursor);
      for (var i = 0; i < n; i++) {
        final e = _events[i];
        out.add(EngineEvent(e.type, e.env, e.a, e.b, e.time, e.x, e.y, e.z, e.w, e.u));
      }
      if (n < _eventCap) return out;
    }
  }

  EngineDiagnostics diagnostics() {
    _b.diagnostics(_diag);
    return EngineDiagnostics._(_diag.ref);
  }
}
