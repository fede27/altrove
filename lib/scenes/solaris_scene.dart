// drawSol() and solY() (L1021-L1049): two suns over a slow plasma ocean, lights that answer,
// mimoids rising where the ocean imitates, symmetriads and the returning guest.

import 'dart:math' as math;
import 'dart:ui';

import 'package:altrove_engine/altrove_engine.dart';

import '../gen/ref_tables.g.dart';
import 'paint_util.dart';
import 'scene.dart';

class _Mimoid {
  _Mimoid(this.kind, this.x, this.p, this.t0, this.dur, this.seed);
  final int kind;  // 0 mimo, 1 sym, 2 guest
  final double x, p, t0, dur, seed;
}

class SolarisScene extends Scene {
  SolarisScene(this.particles);

  final SceneParticles particles;
  final List<double> _flash = List.filled(altMaxOrbs, 0);
  final List<EngineEvent> _pending = [];
  final List<_Mimoid> _mimoids = [];
  final List<Offset> _pos = List.filled(altMaxOrbs, const Offset(-99, -99));
  final math.Random _random = math.Random();
  int _orbs = 0;

  static final Rgb _srSun = palettes['SR']!['sun']!, _sbSun = palettes['SB']!['sun']!, _srHi = palettes['SR']!['hi']!, _sbHi = palettes['SB']!['hi']!;
  static Rgb _c(String k, double x) => mix(palettes['SR']![k]!, palettes['SB']![k]!, x);

  @override
  Color accent(EngineSnapshot s) => rgb(mix(_srSun, _sbSun, s.params[0]));

  @override
  void reset() {
    _mimoids.clear();
    _pending.clear();
  }

  @override
  void onEvent(EngineEvent e) {
    if (e.type == AltEv.flash) {
      _pending.add(e);
    } else if (e.type == AltEv.mimoid) {
      _mimoids.add(_Mimoid(e.a, e.x, e.y, e.time, e.z, e.w));
    }
  }

  // solY(pp, sx, t) (L1021)
  double _solY(double pp, double sx, double t, double w, double h, double plasma, double wind, bool rm) {
    final hz = h * .44, y0 = hz + (h - hz) * pp * 1.02, amp = (2 + pp * 26) * (.3 + plasma * .9), k = 1 / (.3 + pp), xr = sx - w / 2;
    final tt = rm ? 0.0 : t;
    return y0 + amp * (.6 * math.sin(xr * .0045 * k + tt * .13 + pp * 9) + .3 * math.sin(xr * .012 * k - tt * .09 + pp * 21) + wind * .15 * math.sin(xr * .03 * k + tt * .5 + pp * 40));
  }

  @override
  void paint(Canvas cx, Size size, SceneFrame f) {
    final s = f.snap, w = size.width, h = size.height, t = f.t, tw = f.audioNow, rm = f.reducedMotion;
    final x = f.p('axis'), fog = f.p('fog'), plasma = f.p('plasma'), wind = f.p('wind');
    _pending.removeWhere((e) {
      if (e.time > tw) return false;
      if (e.a >= 0 && e.a < altMaxOrbs) _flash[e.a] = 1;
      return true;
    });
    _mimoids.removeWhere((m) => tw >= m.t0 + m.dur);
    final hz = h * .44, hi = _c('hi', x);
    cx.drawRect(Rect.fromLTWH(0, 0, w, hz + 1), Paint()..shader = linear(Offset.zero, Offset(0, hz), const [0, 1], [rgb(_c('top', x)), rgb(_c('bot', x))]));
    final sr0 = math.max(10.0, math.min(w, h) * .055);
    for (final (sx, sy, col, vis) in [
      (w * .28, hz + h * .05 - (1 - x) * h * .32, _srSun, 1 - x),
      (w * .74, hz + h * .05 - x * h * .32, _sbSun, x),
    ]) {
      final rr = sr0 * (7 + 2 * math.sin(t * .4));
      glow(cx, Offset(sx, sy), rr, rgb(col, .55 * (.3 + .7 * vis)), rgb(col, 0));
      cx.drawCircle(Offset(sx, sy), sr0, fill(rgb(col, .95 - fog * .4)));
    }
    cx.drawRect(Rect.fromLTWH(0, hz, w, h - hz), Paint()..shader = linear(Offset(0, hz), Offset(0, h), const [0, 1], [rgb(_c('s0', x)), rgb(_c('s1', x))]));
    const n = 16;
    final step = math.max(8.0, w / 90);
    final lines = <(double, List<Offset>)>[];
    for (var i = 0; i <= n; i++) {
      final pp = math.pow(i / n, 1.7).toDouble();
      final pts = <Offset>[];
      for (var sx = -20.0; sx <= w + 20; sx += step) {
        pts.add(Offset(sx, _solY(pp, sx, t, w, h, plasma, wind, rm)));
      }
      lines.add((pp, pts));
    }
    final stops = [0.0, .16, .28, .4, .62, .74, .86, 1.0];
    final colors = [rgb(hi, .25), rgb(hi, .25), rgb(_srHi, .2 + .8 * (1 - x)), rgb(hi, .25), rgb(hi, .25), rgb(_sbHi, .2 + .8 * x), rgb(hi, .25), rgb(hi, .25)];
    final lg = linear(Offset.zero, Offset(w, 0), stops, colors);
    for (var i = 1; i <= n; i++) {
      final (pp, b) = lines[i];
      final a = lines[i - 1].$2;
      final band = Path()..addPolygon([...a, ...b.reversed], true);
      cx.drawPath(band, fill(rgb(mix(_c('s0', x), _c('s1', x), pp), i % 2 == 1 ? .55 : .35)));
      final crest = Path()..addPolygon(b, false);
      cx.drawPath(
          crest,
          Paint()
            ..shader = lg
            ..style = PaintingStyle.stroke
            ..strokeWidth = 1 + pp * 2.2
            ..color = Color.fromRGBO(255, 255, 255, (.25 + .6 * pp * (1 - fog * .4)).clamp(0.0, 1.0)));
    }
    _orbs = s.orbs.length;
    for (var i = 0; i < _orbs; i++) {
      final v = s.orbs[i], pp = v.bp;
      final sx = w / 2 + (v.bx - .5) * w * (.3 + pp * .9), sy = _solY(pp, sx, t, w, h, plasma, wind, rm) + 4 + pp * 6, rx = 7 + pp * 18, ry = rx * .36;
      _pos[i] = Offset(sx, sy);
      _flash[i] = math.max(0, _flash[i] - f.fdt * .3);
      final fl = _flash[i];
      final ph = f.phase(v), fr = ph - ph.floorToDouble(), gR = (8 + pp * 16) * (1 + fl * 2 + .15 * math.sin(t * .7 + v.bx * 9));
      glow(cx, Offset(sx, sy), gR, rgb(hi, (v.muted ? .08 : .22) + fl * .5), rgb(hi, 0));
      final oval = Rect.fromCenter(center: Offset(sx, sy), width: rx * 2, height: ry * 2);
      if (v.muted) {
        dashedOval(cx, oval, stroke(rgb(hi, .14), 1), 2, 5);
      } else {
        cx.drawOval(oval, stroke(rgb(hi, .14), 1));
        cx.drawArc(oval, math.pi / 2, fr * math.pi * 2, false, stroke(rgb(hi, .55), 1.3));
      }
    }
    for (final m in _mimoids) {
      final k = (tw - m.t0) / m.dur;
      if (k < 0 || k > 1) continue;
      final hh = math.sin(math.pi * k), pp = m.p, sx = w / 2 + (m.x - .5) * w * (.3 + pp * .9), sy = _solY(pp, sx, t, w, h, plasma, wind, rm);
      final r = math.min(w, h) * .09 * (.6 + pp);
      if (m.kind == 0) {
        final path = Path();
        for (var j = 0; j <= 24; j++) {
          final a = math.pi * j / 24, rr = r * (1 + .25 * math.sin(3 * a + m.seed) + .15 * math.sin(5 * a + m.seed * 2));
          final pt = Offset(sx + math.cos(a) * rr * .8, sy - math.sin(a) * rr * hh * 1.3);
          j == 0 ? path.moveTo(pt.dx, pt.dy) : path.lineTo(pt.dx, pt.dy);
        }
        path.close();
        cx.drawPath(path, Paint()..shader = linear(Offset(0, sy - r * 1.6 * hh - 1), Offset(0, sy), const [0, 1], [rgb(hi, .42 * hh), rgb(hi, .04)]));
        cx.drawPath(path, stroke(rgb(hi, .55 * hh), 1));
      } else if (m.kind == 1) {
        final cy = sy - r * 1.1 * hh;
        final p = stroke(rgb(hi, .5 * hh), 1);
        for (var j = 0; j < 8; j++) {
          cx.save();
          cx.translate(sx, cy);
          cx.rotate(j * math.pi / 8 + t * .04);
          cx.drawOval(Rect.fromCenter(center: Offset.zero, width: r * 2.2 * hh, height: r * .48 * hh), p);
          cx.restore();
        }
        cx.drawCircle(Offset(sx, cy), r * .3 * hh, p);
      } else {
        final cy = sy - r * 1.7 * hh;
        glow(cx, Offset(sx, cy), r * 2.2, rgb(hi, .35 * hh), rgb(hi, 0));
        cx.drawOval(Rect.fromCenter(center: Offset(sx, cy), width: r * .44, height: (r * 1.7 * hh + 1) * 2),
            Paint()..shader = linear(Offset(0, sy - r * 3.4 * hh - 1), Offset(0, sy), const [0, 1], [rgb(hi, .75 * hh), rgb(hi, .05)]));
      }
    }
    overlays(cx, size, t, _c('fog', x), fog, true, s.age, particles.blobs, rm, _random);
  }

  @override
  SceneTap? hitTest(Offset p) {
    double best = 30;
    int? hit;
    for (var i = 0; i < _orbs; i++) {
      final d = (p - _pos[i]).distance;
      if (d < best) {
        best = d;
        hit = i;
      }
    }
    return hit == null ? null : TapVoice(hit);
  }
}
