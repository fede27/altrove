// drawSea() and seaY() (L984-L1019): perspective swell lines under a breathing moon, buoys whose
// rings fill as their loop turns, ripples when a buoy sounds, the passing waves.

import 'dart:math' as math;
import 'dart:ui';

import 'package:altrove_engine/altrove_engine.dart';

import '../gen/ref_tables.g.dart';
import 'paint_util.dart';
import 'scene.dart';

class _Wave {
  _Wave(this.t0, this.d, this.size);
  final double t0, d, size;
}

class _Ripple {
  _Ripple(this.i, this.t0);
  final int i;
  final double t0;
}

class SeaScene extends Scene {
  SeaScene(this.particles);

  final SceneParticles particles;
  final List<double> _flash = List.filled(altMaxOrbs, 0);
  final List<EngineEvent> _pending = [];
  final List<_Wave> _waves = [];
  final List<_Ripple> _ripples = [];
  final List<Offset> _pos = List.filled(altMaxOrbs, const Offset(-99, -99));
  final math.Random _random = math.Random();
  int _orbs = 0;

  static Rgb _c(String k, double x) => mix(palettes['RIVA']![k]!, palettes['LARGO']![k]!, x);

  @override
  Color accent(EngineSnapshot s) => rgb(_c('moon', s.params[0]));

  @override
  void reset() {
    _waves.clear();
    _ripples.clear();
    _pending.clear();
  }

  @override
  void onEvent(EngineEvent e) {
    if (e.type == AltEv.flash || e.type == AltEv.wave) _pending.add(e);
  }

  // seaY(p, sx, t) (L984)
  double _seaY(double p, double sx, double t, double tw, double w, double h, double waves, double wind, bool rm) {
    final hz = h * .36, y0 = hz + (h - hz) * p * 1.02, amp = (1.2 + p * 15) * (.3 + waves * .95), k = 1 / (.25 + p), xr = sx - w / 2;
    final tt = rm ? 0.0 : t;
    var y = y0 +
        amp * (.55 * math.sin(xr * .010 * k + tt * .6 + p * 28) + .28 * math.sin(xr * .027 * k - tt * 1.05 + p * 47) + wind * .25 * math.sin(xr * .07 * k + tt * 2.3 + p * 90));
    for (final wv in _waves) {
      final u = (tw - wv.t0) / (wv.d * .88);
      if (u < 0 || u > 1.15) continue;
      final c = math.pow(u, 1.5), d = (p - c) / .055;
      y -= math.exp(-d * d) * wv.size * (2 + p * 30);
    }
    return y;
  }

  @override
  void paint(Canvas cx, Size size, SceneFrame f) {
    final s = f.snap, w = size.width, h = size.height, t = f.t, tw = f.audioNow;
    final x = f.p('axis'), fog = f.p('fog'), waves = f.p('waves'), wind = f.p('wind');
    final rm = f.reducedMotion;
    _pending.removeWhere((e) {
      if (e.time > tw) return false;
      if (e.type == AltEv.wave) {
        _waves.add(_Wave(e.time, e.x, e.y));
      } else if (e.a >= 0 && e.a < altMaxOrbs) {
        _flash[e.a] = 1;
        _ripples.add(_Ripple(e.a, e.time));
      }
      return true;
    });
    _waves.removeWhere((wv) => tw - wv.t0 >= wv.d + 4);
    _ripples.removeWhere((r) => tw - r.t0 >= 7);

    final hz = h * .36, moon = _c('moon', x), line = _c('line', x);
    cx.drawRect(Rect.fromLTWH(0, 0, w, hz + 1), Paint()..shader = linear(Offset.zero, Offset(0, hz), const [0, 1], [rgb(_c('top', x)), rgb(_c('bot', x))]));
    cx.drawRect(Rect.fromLTWH(0, hz, w, h - hz), Paint()..shader = linear(Offset(0, hz), Offset(0, h), const [0, 1], [rgb(_c('st', x)), rgb(_c('sb', x))]));
    final mx = w * .64, my = hz - h * .13, mr = math.max(8.0, math.min(w, h) * .045), brth = .5 + .5 * math.sin(t * math.pi * .2);
    final gR = mr * (6 + brth);
    cx.drawRect(Rect.fromLTWH(0, 0, w, hz + mr * 3),
        Paint()..shader = radial(Offset(mx, my), gR, const [0, 1], [rgb(moon, .35 * (1 - fog * .5)), rgb(moon, 0)]));
    cx.drawCircle(Offset(mx, my), mr, fill(rgb(moon, .92 - fog * .5)));
    cx.drawRect(Rect.fromLTWH(0, hz - 12, w, 28),
        Paint()..shader = linear(Offset(0, hz - 12), Offset(0, hz + 16), const [0, .5, 1], [rgb(_c('bot', x), 0), rgb(moon, .18), rgb(_c('st', x), 0)]));
    final n = math.max(22, math.min(44, (h / 16).round())), mu = mx / w;
    final lg = linear(Offset.zero, Offset(w, 0), [0, math.max(.01, mu - .12), mu, math.min(.99, mu + .12), 1],
        [rgb(line, .32), rgb(line, .4), rgb(moon, 1), rgb(line, .4), rgb(line, .32)]);
    for (var i = 0; i < n; i++) {
      final p = math.pow((i + 1) / n, 1.6).toDouble(), step = p > .5 ? 5.0 : 8.0;
      final path = Path();
      for (var sx = -10.0; sx <= w + 10; sx += step) {
        final y = _seaY(p, sx, t, tw, w, h, waves, wind, rm);
        sx < 0 ? path.moveTo(sx, y) : path.lineTo(sx, y);
      }
      final a = ((.14 + .72 * p) * (1 - fog * .45)).clamp(0.0, 1.0);
      cx.drawPath(
          path,
          Paint()
            ..shader = lg
            ..style = PaintingStyle.stroke
            ..strokeWidth = .6 + p * 1.5
            ..color = Color.fromRGBO(255, 255, 255, a));
    }
    _orbs = s.orbs.length;
    for (final r in _ripples) {
      if (r.i >= _orbs) continue;
      final v = s.orbs[r.i], c = _pos[r.i];
      final k = (tw - r.t0) / 7, rx = (8 + v.bp * 34) + k * (50 + v.bp * 230), ry = rx * .3, al = (1 - k) * .42;
      cx.drawOval(Rect.fromCenter(center: c, width: rx * 2, height: ry * 2), stroke(rgb(moon, al), 1));
      cx.drawOval(Rect.fromCenter(center: c, width: rx * 1.24, height: ry * 1.24), stroke(rgb(moon, al * .55), 1));
    }
    for (var i = 0; i < _orbs; i++) {
      final v = s.orbs[i], p = v.bp;
      final sx = w / 2 + (v.bx - .5) * w * (.3 + p * .95), sy = _seaY(p, sx, t, tw, w, h, waves, wind, rm) - 2, rx = 6 + p * 18, ry = rx * .38;
      _pos[i] = Offset(sx, sy);
      _flash[i] = math.max(0, _flash[i] - f.fdt * .35);
      final fl = _flash[i];
      final ph = f.phase(v), fr = ph - ph.floorToDouble();
      final oval = Rect.fromCenter(center: Offset(sx, sy), width: rx * 2, height: ry * 2);
      if (v.muted) {
        dashedOval(cx, oval, stroke(rgb(moon, .16), 1), 2, 5);
        cx.drawCircle(Offset(sx, sy), 1.2 + p * 2, fill(rgb(moon, .3)));
        continue;
      }
      cx.drawOval(oval, stroke(rgb(moon, .16), 1));
      cx.drawArc(oval, math.pi / 2, fr * math.pi * 2, false, stroke(rgb(moon, .6), 1.4));
      final gr = (5 + p * 9) * (1 + fl * 2.5);
      glow(cx, Offset(sx, sy), gr, rgb(moon, .3 + fl * .6), rgb(moon, 0));
      cx.drawRect(Rect.fromLTWH(sx - .6, sy + 3, 1.2, (4 + p * 16) * (.5 + fl)), fill(rgb(moon, .25 + fl * .4)));
      cx.drawCircle(Offset(sx, sy), 1.3 + p * 2.8 + fl * 1.5, fill(const Color.fromRGBO(255, 255, 255, .92)));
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
