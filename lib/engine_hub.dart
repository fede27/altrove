// The app's single connection to the native engine: polls snapshots and events, keeps a smooth
// estimate of the audio time being *heard*, dispatches events and persists S (ARCHITECTURE §7).

import 'dart:async';
import 'dart:convert';

import 'package:altrove_engine/altrove_engine.dart';
import 'package:flutter/foundation.dart';
import 'package:shared_preferences/shared_preferences.dart';

import 'core/seed.dart';
import 'gen/ref_tables.g.dart';

const String stateKey = 'tdn-v2';

Map<String, dynamic> jsonDecodeObject(String s) => jsonDecode(s) as Map<String, dynamic>;

/// Smooth estimate of the audio time currently coming out of the speaker. The engine renders in
/// bursts (callbacks of ~43 ms on the reference phone) and ahead of playback by the output
/// latency; scenes need a steady clock aligned with what is heard.
class AudioClock {
  final Stopwatch _watch = Stopwatch()..start();
  double? _base;
  double _baseAt = 0;

  double get now => _base == null ? 0 : _base! + (_watch.elapsedMicroseconds / 1e6 - _baseAt);

  void observe(double renderedTime, double latencySeconds) {
    final candidate = renderedTime - latencySeconds;
    final t = _watch.elapsedMicroseconds / 1e6;
    if (_base == null || (now - candidate).abs() > 0.25) {
      _base = candidate;
      _baseAt = t;
      return;
    }
    // Follow slowly: bursts make single observations jumpy.
    final err = candidate - now;
    _base = now + err * 0.02;
    _baseAt = t;
  }
}

class EngineHub extends ChangeNotifier {
  EngineHub._(this.engine, this._prefs);

  final AltroveEngine engine;
  final SharedPreferences _prefs;
  final AudioClock clock = AudioClock();
  late EngineSnapshot snap;
  double _latency = 0.15;
  int _savedVersion = -1;
  Timer? _saveTimer;
  Timer? _poller;
  final List<void Function(EngineEvent)> _listeners = [];
  DateTime _lastNotify = DateTime(0);

  static Future<EngineHub> start() async {
    final prefs = await SharedPreferences.getInstance();
    final engine = AltroveEngine.open();
    if (!engine.attached) {
      final json = prefs.getString(stateKey) ?? '';
      engine.loadState(json, _seedHashes(json));
    }
    final hub = EngineHub._(engine, prefs);
    hub._sendGuest();
    hub.snap = engine.snapshot();
    hub._savedVersion = hub.snap.stateVersion;
    try {
      engine.start();  // the stream runs from launch: the world ticks and the scenes move (silent until play)
    } catch (e) {
      debugPrint('engine start failed: $e');
    }
    hub._latency = _latencyOf(engine);
    // Fallback polling when no frame is being drawn (the scene drives polling while visible).
    hub._poller = Timer.periodic(const Duration(milliseconds: 250), (_) => hub.poll());
    return hub;
  }

  static double _latencyOf(AltroveEngine e) {
    final ms = e.diagnostics().outputLatencyMs;
    return ms > 0 ? ms / 1000 : 0.15;
  }

  /// hash() of each env's normalised seed, from the stored JSON or the defaults.
  static List<int> _seedHashes(String json) {
    Map<String, dynamic> stored = const {};
    try {
      final j = jsonDecodeObject(json);
      final e = j['e'];
      if (e is Map<String, dynamic>) stored = e;
    } catch (_) {}
    return [
      for (final env in envKeys)
        seedHash((stored[env] is Map && (stored[env] as Map)['seed'] is String)
            ? (stored[env] as Map)['seed'] as String
            : envDefaults[env]!['seed'] as String),
    ];
  }

  void addEventListener(void Function(EngineEvent) l) => _listeners.add(l);
  void removeEventListener(void Function(EngineEvent) l) => _listeners.remove(l);

  /// Reads the engine: called every frame by the scene, and by a slow timer otherwise.
  void poll() {
    snap = engine.snapshot();
    clock.observe(snap.engineTime, _latency);
    final events = engine.drainEvents();
    for (final e in events) {
      for (final l in List.of(_listeners)) {
        l(e);
      }
    }
    if (snap.stateVersion != _savedVersion) _scheduleSave();
    final now = DateTime.now();
    if (events.isNotEmpty || now.difference(_lastNotify).inMilliseconds >= 100) {
      _lastNotify = now;
      notifyListeners();
    }
  }

  void _scheduleSave() {
    _saveTimer?.cancel();
    _saveTimer = Timer(const Duration(milliseconds: 400), saveNow);
  }

  /// save() (L249), immediately.
  void saveNow() {
    _saveTimer?.cancel();
    _savedVersion = snap.stateVersion;
    _prefs.setString(stateKey, engine.stateJson());
  }

  void refreshLatency() => _latency = _latencyOf(engine);

  // --- commands: the reference's control listeners --------------------------------------
  int get env => snap.env;
  String get envKey => envKeys[snap.env];
  double param(String key) => snap.params[paramKeys.indexOf(key)];

  void play(bool on) => engine.command(AltCmd.play, a: on ? 1 : 0);
  void setParam(String key, double v) => engine.command(AltCmd.setParam, a: env, b: paramKeys.indexOf(key), value: v);
  void setAge(double v) => engine.command(AltCmd.setAge, value: v);
  void setVolume(double v) => engine.command(AltCmd.setVolume, value: v);
  void setAging(bool on) => engine.command(AltCmd.setAging, a: on ? 1 : 0);
  void setDrift(bool on) => engine.command(AltCmd.setDrift, a: on ? 1 : 0);
  void setSession(int minutes) => engine.command(AltCmd.setSession, a: minutes);
  void setDesc(int minutes) => engine.command(AltCmd.setDesc, a: minutes);
  void applyPreset(int i) => engine.command(AltCmd.preset, a: i);
  void muteVoice(int i) => engine.command(AltCmd.muteVoice, a: i);
  void poke() => engine.command(AltCmd.poke);

  void switchEnv(int e) => engine.command(AltCmd.switchEnv, a: e);
  void setCycle(bool on) => engine.command(AltCmd.setCycle, a: on ? 1 : 0);
  void lofiHold() => engine.command(AltCmd.lofiHold);
  void escherFlip() => engine.command(AltCmd.escherFlip);
  void muteRing(int i) => engine.command(AltCmd.muteRing, a: i);
  void blow() => engine.command(AltCmd.blow);

  /// The seed form (L927): P.seed = value.trim() || 'sogno'; dream().
  void setSeed(String value) {
    final raw = jsTrim(value).isEmpty ? 'sogno' : jsTrim(value);
    engine.command(AltCmd.setSeed, a: env, time: seedHash(raw).toDouble(), text: raw);
    if (envKey == 'solaris') _sendGuest(raw);
  }

  static final RegExp _letter = RegExp(r'\p{L}', unicode: true);

  /// guestPlan()'s input (L572) as JavaScript computes it: (p.seed||'ricordo').toLowerCase(), and
  /// which of its code points are letters (\p{L}). The engine works on these.
  void _sendGuest([String? seed]) {
    String raw = seed ?? '';
    if (seed == null) {
      try {
        final j = jsonDecodeObject(engine.stateJson());
        raw = ((j['e'] as Map)['solaris'] as Map)['seed'] as String;
      } catch (_) {}
    }
    final w = jsToLowerCase(raw.isEmpty ? 'ricordo' : raw);
    var lo = 0, hi = 0, i = 0;
    for (final cp in w.runes) {
      if (i < 64 && _letter.hasMatch(String.fromCharCode(cp))) {
        if (i < 32) {
          lo |= 1 << i;
        } else {
          hi |= 1 << (i - 32);
        }
      }
      i++;
    }
    engine.command(AltCmd.setGuest, a: lo.toSigned(32), b: hi.toSigned(32), units: w.codeUnits.take(64).toList());
  }

  /// The raw seed of the current env, from the persisted JSON.
  String seedText() {
    try {
      final j = jsonDecodeObject(engine.stateJson());
      return ((j['e'] as Map)[envKey] as Map)['seed'] as String;
    } catch (_) {
      return '';
    }
  }

  @override
  void dispose() {
    _poller?.cancel();
    _saveTimer?.cancel();
    super.dispose();
  }
}
