// dart:ffi bindings for src/bridge/altrove_engine.h.
// Hand-written (ffigen needs libclang, not available on every machine); keep in sync with the
// header — test/bindings_layout_test.dart checks the struct sizes.

import 'dart:ffi';

const int altMaxOrbs = 8;
const int altKeyCount = 25;
const int altMaxRings = 6;

final class AltCommand extends Struct {
  @Int32()
  external int type;
  @Int32()
  external int a;
  @Int32()
  external int b;
  @Double()
  external double value;
  @Double()
  external double time;
  @Int32()
  external int textLen;
  @Array(64)
  external Array<Uint16> text;
}

final class AltEvent extends Struct {
  @Int32()
  external int type;
  @Int32()
  external int env;
  @Int32()
  external int a;
  @Int32()
  external int b;
  @Double()
  external double time;
  @Double()
  external double x;
  @Double()
  external double y;
  @Double()
  external double z;
  @Double()
  external double w;
  @Double()
  external double u;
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
  external int stateVersion;
  @Int32()
  external int env;
  @Int32()
  external int playing;
  @Int32()
  external int ended;
  @Int32()
  external int modeIndex;
  @Double()
  external double worldNow;
  @Double()
  external double worldAudioTime;
  @Double()
  external double elapsed;
  @Double()
  external double played;
  @Double()
  external double speed;
  @Double()
  external double vol;
  @Double()
  external double age;
  @Int32()
  external int aging;
  @Int32()
  external int drift;
  @Int32()
  external int session;
  @Int32()
  external int desc;
  @Int32()
  external int cycle;
  @Int32()
  external int orbCount;
  @Array(altKeyCount)
  external Array<Double> params;
  @Array(altMaxOrbs)
  external Array<Double> orbPos;
  @Array(altMaxOrbs)
  external Array<Double> orbPeriod;
  @Array(altMaxOrbs)
  external Array<Double> orbNote;
  @Array(altMaxOrbs)
  external Array<Double> orbPan;
  @Array(altMaxOrbs)
  external Array<Double> orbBx;
  @Array(altMaxOrbs)
  external Array<Double> orbBp;
  @Array(altMaxOrbs)
  external Array<Int32> orbMuted;
  @Array(altMaxOrbs)
  external Array<Int32> orbBell;
  @Array(altMaxOrbs)
  external Array<Double> orbSr;
  @Double()
  external double clk;
  @Double()
  external double attn;
  @Double()
  external double escW;
  @Double()
  external double escShT;
  @Int32()
  external int escSd;
  @Int32()
  external int escPc;
  @Int32()
  external int escMode;
  @Array(7)
  external Array<Int32> escPcs;
  @Int32()
  external int ringCount;
  @Array(altMaxRings)
  external Array<Int32> ringM;
  @Array(altMaxRings)
  external Array<Int32> ringRot;
  @Array(altMaxRings)
  external Array<Double> ringAng0;
  @Array(altMaxRings)
  external Array<Double> ringD;
  @Array(altMaxRings)
  external Array<Double> ringStepBase;
  @Array(altMaxRings)
  external Array<Int32> ringMuted;
  @Int32()
  external int mRevealed;
  @Double()
  external double growT;
  @Double()
  external double blowStart;
  @Array(2)
  external Array<Double> bamPh;
  @Double()
  external double mossT;
  @Double()
  external double loBt0;
  @Double()
  external double loBdur;
  @Double()
  external double loBa;
  @Int32()
  external int loHold;
  @Int32()
  external int loSec;
  @Int32()
  external int loBankReady;
  @Int32()
  external int guestWordLen;
  @Array(48)
  external Array<Uint16> guestWord;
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
        loadState = lib.lookupFunction<Int32 Function(Pointer<Char>, Pointer<Uint32>), int Function(Pointer<Char>, Pointer<Uint32>)>(
            'alt_load_state'),
        stateJson = lib.lookupFunction<Int32 Function(Pointer<Char>, Int32), int Function(Pointer<Char>, int)>('alt_state_json'),
        events = lib.lookupFunction<Int32 Function(Pointer<AltEvent>, Int32, Pointer<Uint64>), int Function(Pointer<AltEvent>, int, Pointer<Uint64>)>(
            'alt_events'),
        start = lib.lookupFunction<Int32 Function(), int Function()>('alt_start'),
        stop = lib.lookupFunction<Int32 Function(), int Function()>('alt_stop'),
        sampleRate = lib.lookupFunction<Double Function(), double Function()>('alt_sample_rate'),
        post = lib.lookupFunction<Int32 Function(Pointer<AltCommand>), int Function(Pointer<AltCommand>)>('alt_post'),
        snapshot = lib.lookupFunction<Void Function(Pointer<AltSnapshot>), void Function(Pointer<AltSnapshot>)>('alt_snapshot'),
        diagnostics =
            lib.lookupFunction<Void Function(Pointer<AltDiagnostics>), void Function(Pointer<AltDiagnostics>)>('alt_diagnostics'),
        nativeSizeOf = lib.lookupFunction<Int32 Function(Int32), int Function(int)>('alt_sizeof');

  final int Function(double, Pointer<Char>) create;
  final void Function() destroy;
  final int Function(Pointer<Char>, Pointer<Uint32>) loadState;
  final int Function(Pointer<Char>, int) stateJson;
  final int Function(Pointer<AltEvent>, int, Pointer<Uint64>) events;
  final int Function() start;
  final int Function() stop;
  final double Function() sampleRate;
  final int Function(Pointer<AltCommand>) post;
  final void Function(Pointer<AltSnapshot>) snapshot;
  final void Function(Pointer<AltDiagnostics>) diagnostics;
  final int Function(int) nativeSizeOf;

  /// Throws if the Dart structs do not have the native layout (sizes differ).
  void checkLayout() {
    final pairs = {0: sizeOf<AltCommand>(), 1: sizeOf<AltEvent>(), 2: sizeOf<AltSnapshot>(), 3: sizeOf<AltDiagnostics>()};
    pairs.forEach((which, dart) {
      final native = nativeSizeOf(which);
      if (native != dart) throw StateError('struct $which: native $native bytes, Dart $dart bytes');
    });
  }
}

// Command and event types (keep in sync with the header).
abstract final class AltCmd {
  static const int duck = 3;
  static const int play = 10;
  static const int setParam = 11;
  static const int setAge = 12;
  static const int setVolume = 13;
  static const int setAging = 14;
  static const int setDrift = 15;
  static const int setSession = 16;
  static const int setDesc = 17;
  static const int setSeed = 18;
  static const int preset = 19;
  static const int muteVoice = 20;
  static const int switchEnv = 21;
  static const int poke = 22;
  static const int setCycle = 23;
  static const int lofiHold = 24;
  static const int escherFlip = 25;
  static const int muteRing = 26;
  static const int blow = 27;
  static const int setGuest = 28;
}

abstract final class AltEv {
  static const int flash = 1;
  static const int card = 2;
  static const int sessionEnd = 3;
  static const int dream = 4;
  static const int preset = 5;
  static const int wave = 6;
  static const int mimoid = 7;
  static const int step = 8;
  static const int ring = 9;
  static const int lofi = 10;
  static const int drip = 11;
  static const int leaf = 12;
  static const int bam = 13;
  static const int guest = 14;
  static const int hold = 15;
  static const int flip = 16;
  static const int ringMute = 17;
  static const int blow = 18;
  static const int blowDone = 19;
  static const int ocean = 20;
}
