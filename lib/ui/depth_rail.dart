// The lo-fi depth rail (ARCHITECTURE §9.1 layer 4, §9.4): a thin vertical rail on the right edge,
// down = deeper, with the five stations marked; a light haptic tick at each station crossed.
// Its area is excluded from the system back gesture while it is shown.

import 'dart:math' as math;

import 'package:flutter/material.dart';
import 'package:flutter/services.dart';

import '../gen/ref_tables.g.dart';
import 'texts.dart';
import 'theme.dart';

const _system = MethodChannel('altrove/system');

/// Excludes `rects` (logical pixels) from the system gestures; an empty list clears it.
Future<void> excludeSystemGestures(BuildContext context, List<Rect> rects) async {
  final dpr = MediaQuery.devicePixelRatioOf(context);
  try {
    await _system.invokeMethod('excludeGestures', [
      for (final r in rects) [(r.left * dpr).round(), (r.top * dpr).round(), (r.right * dpr).round(), (r.bottom * dpr).round()],
    ]);
  } on MissingPluginException {
    // not on Android
  }
}

class DepthRail extends StatefulWidget {
  const DepthRail({super.key, required this.value, required this.onChanged, required this.accent, required this.label, this.onDragging});

  final double value;
  final ValueChanged<double> onChanged;
  final ValueChanged<bool>? onDragging;
  final Color accent;
  final String label;

  @override
  State<DepthRail> createState() => _DepthRailState();
}

class _DepthRailState extends State<DepthRail> {
  double? _drag;
  final GlobalKey _key = GlobalKey();

  void _set(Offset local, double height) {
    const pad = 14.0;
    final v = ((local.dy - pad) / (height - 2 * pad)).clamp(0.0, 1.0);
    final before = _drag ?? widget.value;
    if (station(before) != station(v)) HapticFeedback.selectionClick();
    setState(() => _drag = v);
    widget.onChanged((v * 100).roundToDouble() / 100);
  }

  @override
  Widget build(BuildContext context) {
    final v = (_drag ?? widget.value).clamp(0.0, 1.0);
    return LayoutBuilder(builder: (context, c) {
      final h = c.maxHeight;
      return Semantics(
        slider: true,
        label: widget.label,
        value: '${(v * 100).round()}%',
        onIncrease: () => widget.onChanged(math.min(1, v + .05)),
        onDecrease: () => widget.onChanged(math.max(0, v - .05)),
        child: GestureDetector(
          key: _key,
          behavior: HitTestBehavior.opaque,
          onVerticalDragStart: (d) {
            widget.onDragging?.call(true);
            _set(d.localPosition, h);
          },
          onVerticalDragUpdate: (d) => _set(d.localPosition, h),
          onVerticalDragEnd: (_) {
            widget.onDragging?.call(false);
            setState(() => _drag = null);
          },
          onTapUp: (d) {
            _set(d.localPosition, h);
            setState(() => _drag = null);
          },
          child: CustomPaint(size: Size(48, h), painter: _RailPainter(v, widget.accent)),
        ),
      );
    });
  }
}

class _RailPainter extends CustomPainter {
  _RailPainter(this.v, this.accent);
  final double v;
  final Color accent;

  @override
  void paint(Canvas canvas, Size size) {
    const pad = 14.0;
    final x = size.width - 14, top = pad, bottom = size.height - pad, len = bottom - top;
    final track = Paint()
      ..shader = LinearGradient(begin: Alignment.topCenter, end: Alignment.bottomCenter, colors: [AltColors.pearl.withValues(alpha: .7), accent.withValues(alpha: .7)])
          .createShader(Rect.fromLTRB(x - 1.5, top, x + 1.5, bottom))
      ..strokeWidth = 3
      ..strokeCap = StrokeCap.round;
    canvas.drawLine(Offset(x, top), Offset(x, bottom), track);
    final tick = Paint()
      ..color = AltColors.ink.withValues(alpha: .55)
      ..strokeWidth = 1.5;
    for (final e in stationEdges) {
      final y = top + e * len;
      canvas.drawLine(Offset(x - 7, y), Offset(x + 7, y), tick);
    }
    final ty = top + v * len;
    canvas.drawCircle(Offset(x, ty), 16, Paint()..color = accent.withValues(alpha: .16));
    canvas.drawCircle(Offset(x, ty), 9, Paint()..color = AltColors.ink);
  }

  @override
  bool shouldRepaint(covariant _RailPainter old) => old.v != v || old.accent != accent;
}
