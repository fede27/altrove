// Hosts the current scene: a Ticker reads the engine every frame and repaints at the device's full
// resolution, without rebuilding widgets. Stops when the app is not visible (no drawing with the
// screen off, ARCHITECTURE §8.3).

import 'package:altrove_engine/altrove_engine.dart';
import 'package:flutter/foundation.dart';
import 'package:flutter/scheduler.dart';
import 'package:flutter/widgets.dart';

import '../engine_hub.dart';
import 'scene.dart';

class SceneView extends StatefulWidget {
  const SceneView({super.key, required this.hub, required this.scene, required this.env, this.onTapScene, this.lowRate});

  final EngineHub hub;
  final Scene scene;

  /// The environment the scene draws: events of other environments are not its own.
  final int env;
  final void Function(Offset local)? onTapScene;

  /// When true the scene draws at about 30 fps (sheet open, night mode: ARCHITECTURE §8.3, §9.3).
  final ValueListenable<bool>? lowRate;

  @override
  State<SceneView> createState() => _SceneViewState();
}

class _SceneViewState extends State<SceneView> with SingleTickerProviderStateMixin, WidgetsBindingObserver {
  late final Ticker _ticker;
  final ValueNotifier<int> _frame = ValueNotifier(0);
  Duration _last = Duration.zero;
  double _t = 0, _fdt = 0;
  double _swapT = -9;  // swapT (L912): the new scene rises from the dark over 1.6 s

  @override
  void initState() {
    super.initState();
    _ticker = createTicker(_onTick)..start();
    widget.hub.addEventListener(_onEvent);
    WidgetsBinding.instance.addObserver(this);
  }

  void _onEvent(EngineEvent e) {
    if (e.env == widget.env) widget.scene.onEvent(e);
  }

  void _onTick(Duration elapsed) {
    if ((widget.lowRate?.value ?? false) && elapsed - _last < const Duration(milliseconds: 30)) return;
    final dt = (elapsed - _last).inMicroseconds / 1e6;
    _last = elapsed;
    _t = elapsed.inMicroseconds / 1e6;
    _fdt = dt.clamp(0.0, 0.1);
    widget.hub.poll();
    _frame.value++;
  }

  @override
  void didChangeAppLifecycleState(AppLifecycleState state) {
    final visible = state == AppLifecycleState.resumed || state == AppLifecycleState.inactive;
    if (visible && !_ticker.isActive) {
      _last = Duration.zero;
      _ticker.start();
    } else if (!visible && _ticker.isActive) {
      _ticker.stop();
    }
  }

  @override
  void didUpdateWidget(covariant SceneView old) {
    super.didUpdateWidget(old);
    if (old.scene != widget.scene) {
      widget.scene.reset();
      _swapT = _t;
    }
  }

  @override
  void dispose() {
    WidgetsBinding.instance.removeObserver(this);
    widget.hub.removeEventListener(_onEvent);
    _ticker.dispose();
    _frame.dispose();
    super.dispose();
  }

  @override
  Widget build(BuildContext context) {
    final reduced = MediaQuery.of(context).disableAnimations;
    return GestureDetector(
      behavior: HitTestBehavior.opaque,
      onTapUp: (d) => widget.onTapScene?.call(d.localPosition),
      child: Semantics(
        image: true,
        label: null,
        child: CustomPaint(
          size: Size.infinite,
          painter: _ScenePainter(widget.hub, widget.scene, _frame, () => _t, () => _fdt, () => _swapT, reduced),
        ),
      ),
    );
  }
}

class _ScenePainter extends CustomPainter {
  _ScenePainter(this.hub, this.scene, ValueNotifier<int> frame, this.t, this.fdt, this.swapT, this.reduced) : super(repaint: frame);

  final EngineHub hub;
  final Scene scene;
  final double Function() t, fdt, swapT;
  final bool reduced;

  @override
  void paint(Canvas canvas, Size size) {
    if (size.isEmpty) return;
    scene.paint(canvas, size, SceneFrame(t: t(), fdt: fdt(), audioNow: hub.clock.now, snap: hub.snap, reducedMotion: reduced));
    final sw = 1 - (t() - swapT()) / 1.6;
    if (sw > 0) canvas.drawRect(Offset.zero & size, Paint()..color = Color.fromRGBO(5, 4, 10, sw.clamp(0.0, 1.0)));
  }

  @override
  bool shouldRepaint(covariant _ScenePainter old) => old.scene != scene || old.reduced != reduced;
}
