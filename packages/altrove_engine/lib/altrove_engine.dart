/// Dart side of the native engine: lifecycle, commands, snapshots and diagnostics.
///
/// The engine runs on its own audio thread; nothing here waits for it. Calls are cheap and
/// safe from the main isolate (ARCHITECTURE §7).
library;

import 'dart:ffi';
import 'dart:io';

import 'package:ffi/ffi.dart';

import 'src/bindings.dart';

export 'src/bindings.dart' show altCmdTestTone, altCmdMaster, altCmdDuck;

class EngineSnapshot {
  const EngineSnapshot({
    required this.engineTime,
    required this.engineFrame,
    required this.monotonicNs,
    required this.sampleRate,
    required this.running,
    required this.activeVoices,
    required this.activeNodes,
  });

  final double engineTime;
  final int engineFrame;
  final int monotonicNs;
  final double sampleRate;
  final bool running;
  final int activeVoices;
  final int activeNodes;
}

class EngineDiagnostics {
  const EngineDiagnostics({
    required this.callbacks,
    required this.xruns,
    required this.clampedSamples,
    required this.nonfiniteSamples,
    required this.stolenVoices,
    required this.maxCallbackMs,
    required this.loadAvg,
    required this.loadMax,
    required this.outputLatencyMs,
    required this.callbackFrames,
    required this.performanceMode,
  });

  final int callbacks;
  final int xruns;
  final int clampedSamples;
  final int nonfiniteSamples;
  final int stolenVoices;
  final double maxCallbackMs;
  final double loadAvg;
  final double loadMax;
  final double outputLatencyMs;
  final int callbackFrames;
  final int performanceMode;
}

class EngineException implements Exception {
  EngineException(this.what, this.code);
  final String what;
  final int code;
  @override
  String toString() => 'EngineException($what: $code)';
}

class AltroveEngine {
  AltroveEngine._(this._b);

  static AltroveEngine? _instance;

  /// Loads the native library and creates the engine (once per process).
  static AltroveEngine open({double preferredSampleRate = 0, String cacheDir = ''}) {
    final existing = _instance;
    if (existing != null) return existing;
    final lib = Platform.isAndroid ? DynamicLibrary.open('libaltrove_engine.so') : DynamicLibrary.process();
    final engine = AltroveEngine._(AltBindings(lib));
    final dir = cacheDir.toNativeUtf8();
    try {
      final r = engine._b.create(preferredSampleRate, dir.cast());
      if (r != 0) throw EngineException('alt_create', r);
    } finally {
      malloc.free(dir);
    }
    return _instance = engine;
  }

  final AltBindings _b;
  final Pointer<AltCommand> _cmd = calloc<AltCommand>();
  final Pointer<AltSnapshot> _snap = calloc<AltSnapshot>();
  final Pointer<AltDiagnostics> _diag = calloc<AltDiagnostics>();

  double get sampleRate => _b.sampleRate();

  void start() {
    final r = _b.start();
    if (r != 0) throw EngineException('alt_start', r);
  }

  void stop() => _b.stop();

  /// Queues a command for the audio thread. Returns false if the queue is full.
  bool post(int type, {int a = 0, int b = 0, double value = 0, double time = 0}) {
    _cmd.ref
      ..type = type
      ..a = a
      ..b = b
      ..value = value
      ..time = time
      ..textLen = 0;
    return _b.post(_cmd) == 0;
  }

  EngineSnapshot snapshot() {
    _b.snapshot(_snap);
    final s = _snap.ref;
    return EngineSnapshot(
      engineTime: s.engineTime,
      engineFrame: s.engineFrame,
      monotonicNs: s.monotonicNs,
      sampleRate: s.sampleRate,
      running: s.running != 0,
      activeVoices: s.activeVoices,
      activeNodes: s.activeNodes,
    );
  }

  EngineDiagnostics diagnostics() {
    _b.diagnostics(_diag);
    final d = _diag.ref;
    return EngineDiagnostics(
      callbacks: d.callbacks,
      xruns: d.xruns,
      clampedSamples: d.clampedSamples,
      nonfiniteSamples: d.nonfiniteSamples,
      stolenVoices: d.stolenVoices,
      maxCallbackMs: d.maxCallbackMs,
      loadAvg: d.loadAvg,
      loadMax: d.loadMax,
      outputLatencyMs: d.outputLatencyMs,
      callbackFrames: d.callbackFrames,
      performanceMode: d.performanceMode,
    );
  }
}
