// drawMandala() and deposit() (L1124-L1150, L537-L539): concentric rhythm rings with their hit
// polygons, sand grains deposited with symmetry on every hit, blown away by the wind or at the
// end of the session.

import 'dart:math' as math;
import 'dart:typed_data';
import 'dart:ui';

import 'package:altrove_engine/altrove_engine.dart';

import '../core/js_math.dart';
import '../gen/ref_tables.g.dart';
import 'paint_util.dart';
import 'scene.dart';

class _Grain {
  _Grain(this.th, this.rf, this.c, this.a);
  final double th, rf, a;
  final int c;
}

class _RingState {
  int lastS = 0;
  double lastT = 0;
  final Map<int, double> fl = {};
}

class MandalaScene extends Scene {
  MandalaScene(this.particles);

  final SceneParticles particles;
  final List<EngineEvent> _pending = [];
  final List<_Grain> _grains = [];
  final List<_RingState> _rings = List.generate(altMaxRings, (_) => _RingState());
  final math.Random _random = math.Random();
  double _rm = 1;
  Offset _center = Offset.zero;
  int _allowed = 0;

  static Rgb _c(String k, double x) => mix(palettes['MW']![k]!, palettes['MM']![k]!, x);
  double _ringR(int i) => _rm * (.17 + i * .155);

  @override
  Color accent(EngineSnapshot s) => rgb(_c('g0', s.params[0]));

  @override
  void reset() {
    _pending.clear();
    _grains.clear();
    for (final r in _rings) {
      r.fl.clear();
    }
  }

  @override
  void onEvent(EngineEvent e) {
    if (e.type == AltEv.ring) {
      _pending.add(e);
    } else if (e.type == AltEv.blowDone) {
      _grains.clear();
    }
  }

  static int _kOf(Ring r, double dens) => math.max(1, math.min(r.m - 1, jsRound(r.m * r.d * (.3 + dens * 1.4)).toInt()));
  static bool _isHit(Ring r, int s, double dens) {
    final k = _kOf(r, dens);
    return ((s + r.rot) * k) % r.m < k;
  }

  // deposit(i, s) (L537)
  void _deposit(int i, int s, Ring r, double sym) {
    final folds = 4 + jsRound(sym * 8).toInt(), base = 2 * math.pi * s / r.m + r.ang0 - math.pi / 2, rf = .17 + i * .155;
    for (var f = 0; f < folds; f++) {
      final th = base + 2 * math.pi * f / folds;
      for (var g = 0; g < 6; g++) {
        _grains.add(_Grain(th + (_random.nextDouble() - .5) * .03 * (1 + g * .3), rf * (1 + (g - 2.5) * .02 + (_random.nextDouble() - .5) * .012),
            _random.nextDouble() < .3 ? 1 : 0, .5 + _random.nextDouble() * .45));
      }
    }
    if (_grains.length > 8000) _grains.removeRange(0, _grains.length - 8000);
  }

  @override
  void paint(Canvas cx, Size size, SceneFrame f) {
    final s = f.snap, w = size.width, h = size.height, t = f.t, now = f.audioNow;
    final x = f.p('axis'), ox = w / 2, oy = h / 2, ln = _c('line', x), dens = f.p('dens');
    _allowed = 1 + jsRound(f.p('rings') * 5).toInt();
    _rm = math.min(w, h) * .46;
    _center = Offset(ox, oy);
    cx.drawRect(Offset.zero & size, Paint()..shader = radial(_center, math.max(w, h) * .7, const [0, 1], [rgb(_c('bg0', x)), rgb(_c('bg1', x))]));
    final br = .5 + .5 * math.sin(t * math.pi * .2), cr = _rm * (.1 + .03 * br) * (.5 + f.p('drone'));
    glow(cx, _center, cr * 2.5, rgb(_c('g0', x), .45), rgb(_c('g0', x), 0));
    cx.drawCircle(_center, 2.5, fill(rgb(_c('g0', x), .9)));
    _pending.removeWhere((e) {
      if (e.time > now) return false;
      if (e.a >= 0 && e.a < s.rings.length) {
        final r = _rings[e.a];
        r.lastS = e.b;
        r.lastT = e.time;
        if (e.x != 0) {
          r.fl[e.b] = 1;
          if (s.playing) _deposit(e.a, e.b, s.rings[e.a], f.p('sym'));
        }
      }
      return true;
    });
    var blowK = 0.0;
    if (s.blowStart != 0) blowK = math.min(1.0, (now - s.blowStart) / 5);
    final u = s.session != 0 && (s.playing || s.ended) ? s.elapsed / (s.session * 60) : 0.0;
    final sw = math.min(1.0, math.max(blowK, u > .88 ? (u - .88) / .12 : 0.0)), s2 = sw * sw;
    final decay = math.exp(-f.fdt * 2.2);
    for (var i = 0; i < s.rings.length; i++) {
      if (i >= _allowed) continue;
      final r = s.rings[i], st = _rings[i], radius = _ringR(i), on = i < s.mRevealed && !r.muted;
      final circle = Rect.fromCircle(center: _center, radius: radius);
      if (on) {
        cx.drawOval(circle, stroke(rgb(ln, .09), 1));
      } else {
        dashedOval(cx, circle, stroke(rgb(ln, .06), 1), 2, 6);
        continue;
      }
      double ang(int k) => 2 * math.pi * k / r.m + r.ang0 - math.pi / 2;
      final hits = [for (var k = 0; k < r.m; k++) if (_isHit(r, k, dens)) k];
      if (hits.length > 1) {
        cx.drawPath(Path()..addPolygon([for (final k in hits) _center + Offset(math.cos(ang(k)) * radius, math.sin(ang(k)) * radius)], true),
            stroke(rgb(ln, .16 * (1 - sw)), 1));
      }
      for (final k in hits) {
        final a = ang(k), fl = st.fl[k] ?? 0, hp = _center + Offset(math.cos(a) * radius, math.sin(a) * radius);
        if (fl > .02) {
          glow(cx, hp, 6 + fl * 16, rgb(_c('g0', x), .7 * fl), rgb(_c('g0', x), 0));
          st.fl[k] = fl * decay;
        }
        cx.drawCircle(hp, 1.6 + fl * 1.5, fill(rgb(ln, .35 + fl * .5)));
      }
      final sd = r.stepBase / s.speed, cu = (st.lastS + math.min(1.0, math.max(0.0, (now - st.lastT) / sd))) / r.m;
      final ca = 2 * math.pi * cu + r.ang0 - math.pi / 2;
      cx.drawCircle(_center + Offset(math.cos(ca) * radius, math.sin(ca) * radius), 2.2, fill(rgb(_c('g1', x), .75)));
    }
    // the sand, batched: one triangle list per colour with per-grain alpha
    final cols = [_c('g0', x), _c('g1', x)], gs = math.max(1.4, _rm / 210);
    for (var c = 0; c < 2; c++) {
      final pos = <double>[], colors = <int>[];
      for (final g in _grains) {
        if (g.c != c) continue;
        final th = g.th + s2 * (1.5 + g.rf * 3), rr = g.rf * _rm * (1 + s2 * 1.3);
        final px = ox + math.cos(th) * rr, py = oy + math.sin(th) * rr;
        final col = rgb(cols[c], (g.a * (1 - sw)).clamp(0.0, 1.0)).toARGB32();
        pos.addAll([px, py, px + gs, py, px + gs, py + gs, px, py, px + gs, py + gs, px, py + gs]);
        for (var k = 0; k < 6; k++) {
          colors.add(col);
        }
      }
      if (pos.isNotEmpty) {
        cx.drawVertices(Vertices.raw(VertexMode.triangles, Float32List.fromList(pos), colors: Int32List.fromList(colors)), BlendMode.dst, Paint());
      }
    }
    overlays(cx, size, t, _c('bg0', x), f.p('fog'), false, s.age, particles.blobs, f.reducedMotion, _random);
  }

  /// The ring under the tap within 16 px (L1213).
  @override
  SceneTap? hitTest(Offset p) {
    final d = (p - _center).distance;
    double best = 16;
    int? hit;
    for (var i = 0; i < altMaxRings; i++) {
      final dd = (d - _ringR(i)).abs();
      if (dd < best) {
        best = dd;
        hit = i;
      }
    }
    return hit == null ? null : TapRing(hit);
  }
}
