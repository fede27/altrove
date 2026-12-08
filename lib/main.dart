// Phase 2 engine check: opens the native engine, plays a quiet test tone and shows the output
// diagnostics (load, callback size, xruns, latency). Replaced by the real app in phase 3.

import 'dart:async';

import 'package:altrove_engine/altrove_engine.dart';
import 'package:flutter/material.dart';

void main() => runApp(const EngineCheckApp());

class EngineCheckApp extends StatelessWidget {
  const EngineCheckApp({super.key});

  @override
  Widget build(BuildContext context) => MaterialApp(
        title: 'Altrove',
        theme: ThemeData(colorSchemeSeed: const Color(0xFFFF6FA8), brightness: Brightness.dark, useMaterial3: true),
        home: const EngineCheckPage(),
      );
}

class EngineCheckPage extends StatefulWidget {
  const EngineCheckPage({super.key});

  @override
  State<EngineCheckPage> createState() => _EngineCheckPageState();
}

class _EngineCheckPageState extends State<EngineCheckPage> {
  AltroveEngine? _engine;
  String? _error;
  bool _playing = false;
  bool _tone = false;
  Timer? _timer;

  @override
  void initState() {
    super.initState();
    try {
      _engine = AltroveEngine.open();
    } catch (e) {
      _error = '$e';
    }
    _timer = Timer.periodic(const Duration(milliseconds: 500), (_) => setState(() {}));
  }

  @override
  void dispose() {
    _timer?.cancel();
    super.dispose();
  }

  void _togglePlay() {
    final e = _engine;
    if (e == null) return;
    setState(() {
      try {
        _playing ? e.stop() : e.start();
        _playing = !_playing;
      } catch (err) {
        _error = '$err';
      }
    });
  }

  void _toggleTone() {
    _tone = !_tone;
    _engine?.post(altCmdTestTone, a: _tone ? 1 : 0);
    setState(() {});
  }

  @override
  Widget build(BuildContext context) {
    final e = _engine;
    final s = e?.snapshot();
    final d = e?.diagnostics();
    final rows = <(String, String)>[
      if (_error != null) ('Errore', _error!),
      if (s != null) ...[
        ('Frequenza', '${s.sampleRate.toStringAsFixed(0)} Hz'),
        ('Uscita', s.running ? 'attiva' : 'ferma'),
        ('Tempo audio', '${s.engineTime.toStringAsFixed(1)} s'),
        ('Voci attive', '${s.activeVoices}'),
      ],
      if (d != null) ...[
        ('Callback', '${d.callbacks} da ${d.callbackFrames} campioni'),
        ('Modalità', ['normale', 'risparmio', 'bassa latenza'][d.performanceMode.clamp(0, 2)]),
        ('Carico medio', '${(d.loadAvg * 100).toStringAsFixed(1)} %'),
        ('Carico massimo', '${(d.loadMax * 100).toStringAsFixed(1)} %'),
        ('Callback più lungo', '${d.maxCallbackMs.toStringAsFixed(2)} ms'),
        ('Latenza', d.outputLatencyMs < 0 ? 'sconosciuta' : '${d.outputLatencyMs.toStringAsFixed(0)} ms'),
        ('Xrun', '${d.xruns}'),
        ('Campioni tagliati / non finiti', '${d.clampedSamples} / ${d.nonfiniteSamples}'),
      ],
    ];
    return Scaffold(
      appBar: AppBar(title: const Text('Altrove · verifica del motore')),
      body: ListView(
        padding: const EdgeInsets.all(16),
        children: [
          Row(children: [
            Expanded(child: FilledButton(onPressed: _togglePlay, child: Text(_playing ? 'Ferma uscita' : 'Avvia uscita'))),
            const SizedBox(width: 12),
            Expanded(child: OutlinedButton(onPressed: _toggleTone, child: Text(_tone ? 'Tono spento' : 'Tono di prova'))),
          ]),
          const SizedBox(height: 16),
          for (final (k, v) in rows)
            ListTile(dense: true, title: Text(k), trailing: Text(v, style: const TextStyle(fontFeatures: [FontFeature.tabularFigures()]))),
        ],
      ),
    );
  }
}
