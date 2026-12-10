// Common shape of the scene ports: one painter per environment, fed every frame with the engine's
// snapshot, the heard audio time and the events (ARCHITECTURE §8).

import 'dart:ui';

import 'package:altrove_engine/altrove_engine.dart';

class SceneFrame {
  const SceneFrame({required this.t, required this.fdt, required this.audioNow, required this.snap, required this.reducedMotion});

  /// Seconds of animation time (the reference's rAF time).
  final double t;

  /// Frame delta, capped at 0.1 s like draw() (L1203).
  final double fdt;

  /// Audio time being heard now (engine time minus output latency, smoothed). The world's clocks
  /// (performance.now() of the ticks, clk(), the audio time) all map onto it.
  final double audioNow;

  final EngineSnapshot snap;
  final bool reducedMotion;

  double p(String key) => snap.params[_keyIndex[key]!];

  /// The orbit phase of loop v now (L966: v.pos + (t - last) * speed / period).
  double phase(Orb v) => v.pos + (audioNow - snap.worldAudioTime) * snap.speed / v.period;

  static final Map<String, int> _keyIndex = {for (var i = 0; i < _keys.length; i++) _keys[i]: i};
  static const _keys = ['axis', 'fog', 'rain', 'umid', 'wind', 'slow', 'waves', 'lap', 'plasma', 'memory', 'mimo', 'dens', 'rings', 'pure', 'drone', 'sym', 'ma', 'water', 'koto', 'meta', 'vert', 'canon', 'amb', 'vinyl', 'swing'];
}

/// What a tap on the scene means (the reference's pointerdown handler, L1208-L1218).
sealed class SceneTap {
  const SceneTap();
}

/// Mute or unmute loop i (terminal, sea, solaris, garden).
class TapVoice extends SceneTap {
  const TapVoice(this.index);
  final int index;
}

/// Mute or unmute ring i (mandala).
class TapRing extends SceneTap {
  const TapRing(this.index);
  final int index;
}

/// Turn the stair (escher: the impossible figure was hit).
class TapFlip extends SceneTap {
  const TapFlip();
}

/// Pause or resume the descent (lo-fi: anywhere).
class TapHold extends SceneTap {
  const TapHold();
}

abstract class Scene {
  void onEvent(EngineEvent e);
  void paint(Canvas canvas, Size size, SceneFrame f);

  /// What a tap at `p` (scene coordinates) does, from the last painted frame.
  SceneTap? hitTest(Offset p);

  /// Light scenes (giardino, escher) want dark system icons (L903).
  bool get isLight => false;

  /// The scene's colour for the UI accent (ARCHITECTURE §8.3).
  Color accent(EngineSnapshot s);

  /// Called when this environment becomes current: transient lists are emptied like switchEnv() does (L912).
  void reset() {}
}
