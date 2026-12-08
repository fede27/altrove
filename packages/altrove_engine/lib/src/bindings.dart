// dart:ffi bindings for src/bridge/altrove_engine.h.
// Hand-written (ffigen needs libclang, not available on every machine); keep in sync with the
// header — test/bindings_layout_test.dart checks the struct sizes.

import 'dart:ffi';

final class AltCommand extends Struct {
  @Int32()
  external int type;
  @Int32()
  external int a;
  @Int32()
  external int b;
  @Float()
  external double value;
  @Double()
  external double time;
  @Int32()
  external int textLen;
  @Array(64)
  external Array<Uint16> text;
}

final class AltSnapshot extends Struct {
  @Double()
  external double engineTime;
  @Int64()
  external int engineFrame;
  @Int64()
  external int monotonicNs;
  @Double()
  external double sampleRate;
  @Int32()
  external int running;
  @Int32()
  external int activeVoices;
  @Int32()
  external int activeNodes;
  @Int32()
  external int reserved;
}

final class AltDiagnostics extends Struct {
  @Int64()
  external int callbacks;
  @Int64()
  external int frames;
  @Int64()
  external int xruns;
  @Int64()
  external int clampedSamples;
  @Int64()
  external int nonfiniteSamples;
  @Int64()
  external int stolenVoices;
  @Int64()
  external int droppedNodes;
  @Int64()
  external int leakedVoices;
  @Double()
  external double maxCallbackMs;
  @Double()
  external double loadAvg;
  @Double()
  external double loadMax;
  @Double()
  external double outputLatencyMs;
  @Int32()
  external int callbackFrames;
  @Int32()
  external int performanceMode;
}

class AltBindings {
  AltBindings(DynamicLibrary lib)
      : create = lib.lookupFunction<Int32 Function(Double, Pointer<Char>), int Function(double, Pointer<Char>)>('alt_create'),
        destroy = lib.lookupFunction<Void Function(), void Function()>('alt_destroy'),
        start = lib.lookupFunction<Int32 Function(), int Function()>('alt_start'),
        stop = lib.lookupFunction<Int32 Function(), int Function()>('alt_stop'),
        sampleRate = lib.lookupFunction<Double Function(), double Function()>('alt_sample_rate'),
        post = lib.lookupFunction<Int32 Function(Pointer<AltCommand>), int Function(Pointer<AltCommand>)>('alt_post'),
        snapshot = lib.lookupFunction<Void Function(Pointer<AltSnapshot>), void Function(Pointer<AltSnapshot>)>('alt_snapshot'),
        diagnostics =
            lib.lookupFunction<Void Function(Pointer<AltDiagnostics>), void Function(Pointer<AltDiagnostics>)>('alt_diagnostics');

  final int Function(double, Pointer<Char>) create;
  final void Function() destroy;
  final int Function() start;
  final int Function() stop;
  final double Function() sampleRate;
  final int Function(Pointer<AltCommand>) post;
  final void Function(Pointer<AltSnapshot>) snapshot;
  final void Function(Pointer<AltDiagnostics>) diagnostics;
}

// Command types (keep in sync with the header).
const int altCmdTestTone = 1;
const int altCmdMaster = 2;
const int altCmdDuck = 3;
