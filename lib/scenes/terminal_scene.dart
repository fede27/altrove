// drawTerminal() (L958-L983): tilted orbits around a breathing light, rain streaks, overlays.

import 'dart:math' as math;
import 'dart:ui';

import 'package:altrove_engine/altrove_engine.dart';

import '../core/js_math.dart';
import '../gen/ref_tables.g.dart';
import 'paint_util.dart';
import 'scene.dart';

class TerminalScene extends Scene {
  TerminalScene(this.particles);

  final SceneParticles particles;
  final List<double> _flash = List.filled(altMaxOrbs, 0);
  final List<EngineEvent> _pending = [];
  final math.Random _random = math.Random();

  // Geometry of the last frame, for hit tests (geo, L962).
  Offset _center = Offset.zero;
  double _r = 1;
  static const double _tilt = -.1;
  int _orbs = 0;

  static final Rgb _dawnTop = palettes['DAWN']!['top']!, _neonTop = palettes['NEON']!['top']!;
  static final Rgb _dawnBot = palettes['DAWN']!['bot']!, _neonBot = palettes['NEON']!['bot']!;
  static final Rgb _dawnCore = palettes['DAWN']!['core']!, _neonCore = palettes['NEON']!['core']!;
  static final Rgb _dawnRing = palettes['DAWN']!['ring']!, _neonRing = palettes['NEON']!['ring']!;
  static final Rgb _dawnFog = palettes['DAWN']!['fog']!, _neonFog = palettes['NEON']!['fog']!;

  double _p(EngineSnapshot s, String k) => s.params[paramKeys.indexOf(k)];

  @override
  bool get isLight => false;

  @override
  Color accent(EngineSnapshot s) => rgb(mix(_dawnCore, _neonCore, _p(s, 'axis')));

  @override
  void onEvent(EngineEvent e) {
    if (e.type == AltEv.flash) _pending.add(e);
  }

  @override
  void paint(Canvas cx, Size size, SceneFrame f) {
    final s = f.snap;
    final w = size.width, h = size.height, t = f.t;
    final x = _p(s, 'axis');

    // Flashes happen when their tick is heard.
    _pending.removeWhere((e) {
      if (e.time > f.audioNow) return false;
      if (e.a >= 0 && e.a < altMaxOrbs) _flash[e.a] = 1;
      return true;
    });

    cx.drawRect(Offset.zero & size,
        Paint()..shader = linear(Offset.zero, Offset(0, h), const [0, 1], [rgb(mix(_dawnTop, _neonTop, x)), rgb(mix(_dawnBot, _neonBot, x))]));
    if (x > .2) {
      cx.drawRect(
          Rect.fromLTWH(0, h * .7, w, h * .3),
          Paint()
            ..shader = linear(Offset(0, h * .7), Offset(0, h), const [0, 1],
                [const Color.fromRGBO(255, 140, 90, 0), Color.fromRGBO(255, 140, 90, (x - .2) * .22)]));
    }
    final r = math.min(w * .5, h * 1.05), ox = w / 2, oy = h * .5;
    _center = Offset(ox, oy);
    _r = r;
    final brth = .5 + .5 * math.sin(t * math.pi * .2);
    final core = mix(_dawnCore, _neonCore, x), ring = mix(_dawnRing, _neonRing, x);
    cx.drawRect(
        Offset.zero & size,
        Paint()
          ..shader = radial(Offset(ox, oy), r * (.32 + brth * .07), const [0, .22, 1], [rgb(core, .6), rgb(core, .2), rgb(core, 0)]));
    cx.save();
    cx.translate(ox, oy);
    cx.rotate(_tilt);
    final rx0 = r * .2, ryMax = r * (.2 + 6 * .1) * .36;
    cx.drawLine(Offset(0, rx0 * .36 - 8), Offset(0, ryMax + 22), stroke(rgb(ring, .3), 1));
    _orbs = s.orbs.length;
    for (var i = 0; i < s.orbs.length; i++) {
      final v = s.orbs[i];
      final rx = r * (.2 + i * .1), ry = rx * .36;
      _flash[i] = math.max(0, _flash[i] - f.fdt * .4);
      final fl = _flash[i];
      final oval = Rect.fromCenter(center: Offset.zero, width: rx * 2, height: ry * 2);
      final ringPaint = stroke(rgb(ring, (v.muted ? .12 : .16) + fl * .55), 1 + fl * 2.5);
      if (v.muted) {
        _dashedOval(cx, oval, ringPaint, 2, 8);
      } else {
        cx.drawOval(oval, ringPaint);
      }
      final ph = f.phase(v);
      final a = math.pi / 2 + 2 * math.pi * (ph - ph.floorToDouble());
      final px = math.cos(a) * rx, py = math.sin(a) * ry, dp = (math.sin(a) + 1) / 2;
      if (v.muted) {
        cx.drawCircle(Offset(px, py), 2 + dp * 2, fill(rgb(ring, .25)));
        continue;
      }
      final rr = 2 + dp * 3.5 + fl * 4;
      cx.drawRect(Rect.fromLTWH(px - rr * 5, py - rr * 5, rr * 10, rr * 10),
          Paint()..shader = radial(Offset(px, py), rr * 5, const [0, 1], [rgb(core, .45 + fl * .4), rgb(core, 0)]));
      cx.drawCircle(Offset(px, py), rr, fill(rgb(const [255, 255, 255], .55 + dp * .4)));
    }
    cx.restore();

    final rain = _p(s, 'rain'), wind = _p(s, 'wind');
    if (rain > .02) {
      final n = (rain * particles.rain.length).floor(), sl = .15 + wind * .6;
      final path = Path();
      for (var i = 0; i < n; i++) {
        final d = particles.rain[i];
        final yy = (jsMod(d.y + (f.reducedMotion ? 0 : t * d.s * .8), 1) * 1.15 - .08) * h;
        final xx = jsMod(d.x + yy / h * sl * .2, 1) * w;
        final len = 10 + d.l * 24;
        path
          ..moveTo(xx, yy)
          ..lineTo(xx - sl * len * .45, yy + len);
      }
      cx.drawPath(path, stroke(rgb(ring, .08 + rain * .14), 1));
    }
    overlays(cx, size, t, mix(_dawnFog, _neonFog, x), _p(s, 'fog'), false, s.age, particles.blobs, f.reducedMotion, _random);
  }

  /// The orbit closest to `p` within 18 px (L1216-L1217).
  @override
  SceneTap? hitTest(Offset p) {
    final dx = p.dx - _center.dx, dy = p.dy - _center.dy;
    final c = math.cos(-_tilt), sn = math.sin(-_tilt);
    final px = dx * c - dy * sn, py = dx * sn + dy * c;
    double best = 18;
    int? hit;
    for (var i = 0; i < _orbs; i++) {
      final rx = _r * (.2 + i * .1), ry = rx * .36;
      final k = math.sqrt((px / rx) * (px / rx) + (py / ry) * (py / ry));
      final hyp = math.sqrt(px * px + py * py);
      final dist = (k - 1).abs() * math.min(rx, hyp == 0 ? rx : hyp);
      if (dist < best) {
        best = dist;
        hit = i;
      }
    }
    return hit == null ? null : TapVoice(hit);
  }

  void _dashedOval(Canvas cx, Rect oval, Paint paint, double on, double off) => dashedOval(cx, oval, paint, on, off);
}
