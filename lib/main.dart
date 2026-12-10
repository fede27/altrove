// Altrove: generative dream soundscapes. Opens the native engine, restores S from `tdn-v2` and
// shows the current environment edge to edge (ARCHITECTURE §3, §9).

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';
import 'package:flutter_localizations/flutter_localizations.dart';

import 'engine_hub.dart';
import 'l10n/app_localizations.dart';
import 'scenes/escher_scene.dart';
import 'scenes/garden_scene.dart';
import 'scenes/lofi_scene.dart';
import 'scenes/mandala_scene.dart';
import 'scenes/paint_util.dart';
import 'scenes/scene.dart';
import 'scenes/sea_scene.dart';
import 'scenes/solaris_scene.dart';
import 'scenes/terminal_scene.dart';
import 'ui/shell.dart';
import 'ui/theme.dart';

Future<void> main() async {
  WidgetsFlutterBinding.ensureInitialized();
  SystemChrome.setEnabledSystemUIMode(SystemUiMode.edgeToEdge);
  final hub = await EngineHub.start();
  runApp(AltroveApp(hub: hub));
}

class AltroveApp extends StatefulWidget {
  const AltroveApp({super.key, required this.hub});
  final EngineHub hub;

  @override
  State<AltroveApp> createState() => _AltroveAppState();
}

class _AltroveAppState extends State<AltroveApp> {
  // One painter per environment, in envKeys order, sharing the seeded particles (L949, L1152).
  late final List<Scene> _scenes = () {
    final p = SceneParticles();
    return <Scene>[TerminalScene(p), SeaScene(p), SolarisScene(p), MandalaScene(p), GardenScene(p), EscherScene(p), LofiScene(p)];
  }();

  @override
  Widget build(BuildContext context) => MaterialApp(
        debugShowCheckedModeBanner: false,
        onGenerateTitle: (context) => AppLocalizations.of(context).appTitle,
        theme: altroveTheme(AltColors.rose),
        localizationsDelegates: const [
          AppLocalizations.delegate,
          GlobalMaterialLocalizations.delegate,
          GlobalWidgetsLocalizations.delegate,
          GlobalCupertinoLocalizations.delegate,
        ],
        supportedLocales: AppLocalizations.supportedLocales,
        // The system language when supported, Italian otherwise (ARCHITECTURE §11.2).
        localeResolutionCallback: (locale, supported) {
          for (final s in supported) {
            if (s.languageCode == locale?.languageCode) return s;
          }
          return const Locale('it');
        },
        home: Shell(hub: widget.hub, scenes: _scenes),
      );
}
