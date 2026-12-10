// drawEscher() (L1052-L1082): a tessellation that slowly metamorphoses, tiles lighting up with the
// motif and its canon, the impossible tribar with the dot climbing the endless stair.

import 'dart:math' as math;
import 'dart:ui';

import 'package:altrove_engine/altrove_engine.dart';

import '../core/js_math.dart';
import '../gen/ref_tables.g.dart';
import 'paint_util.dart';
import 'scene.dart';

class _Flash {
  _Flash(this.v, this.c);
  double v;
  final int c;
}

class EscherScene extends Scene {
  EscherScene(this.particles);

  final SceneParticles particles;
  final List<EngineEvent> _pending = [];
  final Map<int, _Flash> _fl = {};
  final math.Random _random = math.Random();
  Offset _tb = const Offset(-999, -999);
  double _tbR = 0;

  static Rgb _p(String k) => palettes['EP']![k]!;

  @override
  bool get isLight => true;

  @override
  Color accent(EngineSnapshot s) => rgb(_p('acc'));

  @override
  void reset() {
    _pending.clear();
    _fl.clear();
  }

  @override
  void onEvent(EngineEvent e) {
    if (e.type == AltEv.step) _pending.add(e);
  }

  @override
  void paint(Canvas cx, Size size, SceneFrame f) {
    final s = f.snap, w = size.width, h = size.height, t = f.t, rm = f.reducedMotion;
    final u0 = math.min(w, h), cs = math.max(46.0, u0 / 8.5), cols = (w / cs).ceil() + 1, rows = (h / cs).ceil() + 1;
    final ox0 = (w - cols * cs) / 2, oy0 = (h - rows * cs) / 2;
    const n = 6;
    final meta = f.p('meta');
    final mr = (rm ? 0 : t) * (.004 + meta * .012);
    double mAt(double x, double y) => .5 + .5 * math.sin(2 * math.pi * (x / w * .55 + y / h * .15 - mr));
    _pending.removeWhere((e) {
      if (e.time > f.audioNow) return false;
      final col = jsMod(jsMod(e.a.toDouble(), cols.toDouble()) + cols, cols.toDouble()).toInt();
      final row = math.max(0, math.min(rows - 1, jsRound(rows / 2 - (e.x - 62) / 2.2).toInt()));
      _fl[row * 10000 + col] = _Flash(1, e.b);
      return true;
    });
    // tile edges: horizontal (rows+1) x cols and vertical rows x (cols+1), each N+1 points
    final hE = List.generate(rows + 1, (j) => List.generate(cols, (i) {
          final x0 = ox0 + i * cs, y = oy0 + j * cs, m = mAt(x0 + cs / 2, y), q = math.sin(math.pi * m);
          return [for (var k = 0; k <= n; k++) Offset(x0 + k / n * cs, y + cs * (.2 * m * math.sin(2 * math.pi * k / n) + .12 * q * math.sin(math.pi * k / n)))];
        }));
    final vE = List.generate(rows, (j) => List.generate(cols + 1, (i) {
          final x = ox0 + i * cs, y0 = oy0 + j * cs, m = mAt(x, y0 + cs / 2), q = math.sin(math.pi * m);
          return [for (var k = 0; k <= n; k++) Offset(x + cs * (.2 * q * math.sin(2 * math.pi * k / n) - .12 * m * math.sin(math.pi * k / n)), y0 + k / n * cs)];
        }));
    final ww = .5 + (s.escW - .5) * 1.0, cA = mix(_p('a'), _p('b'), 1 - ww), cB = mix(_p('a'), _p('b'), ww);
    final decay = math.exp(-f.fdt * .8);
    for (var j = 0; j < rows; j++) {
      for (var i = 0; i < cols; i++) {
        final tp = hE[j][i], r = vE[j][i + 1], b = hE[j + 1][i], lf = vE[j][i];
        final path = Path()..moveTo(tp[0].dx, tp[0].dy);
        for (var k = 1; k < tp.length; k++) {
          path.lineTo(tp[k].dx, tp[k].dy);
        }
        for (var k = 1; k < r.length; k++) {
          path.lineTo(r[k].dx, r[k].dy);
        }
        for (var k = b.length - 2; k >= 0; k--) {
          path.lineTo(b[k].dx, b[k].dy);
        }
        for (var k = lf.length - 2; k >= 0; k--) {
          path.lineTo(lf[k].dx, lf[k].dy);
        }
        path.close();
        var col = (i + j) % 2 == 1 ? cB : cA;
        final fl = _fl[j * 10000 + i];
        if (fl != null && fl.v > .01) {
          col = mix(col, fl.c == 1 ? _p('acc2') : _p('acc'), fl.v * .6);
          fl.v *= decay;
        }
        cx.drawPath(path, fill(rgb(col)));
      }
    }
    final grid = Path();
    for (final r in [...hE, ...vE]) {
      for (final pts in r) {
        grid.moveTo(pts[0].dx, pts[0].dy);
        for (var k = 1; k < pts.length; k++) {
          grid.lineTo(pts[k].dx, pts[k].dy);
        }
      }
    }
    cx.drawPath(grid, stroke(rgb(_p('ln'), .28), 1));
    _fl.removeWhere((_, v) => v.v <= .01);

    // impossible tribar: three bars along x, y, z whose ends meet in isometric projection
    const l = 1.0, bw = .26;
    final sc = u0 * .2, c30 = math.cos(math.pi / 6);
    List<double> pr(List<double> q) => [(q[0] - q[1]) * c30, (q[0] + q[1]) * .5 - q[2]];
    Map<String, List<List<double>>> box(double a0, double a1, double b0, double b1, double c0, double c1) => {
          'pa': [[a1, b0, c0], [a1, b1, c0], [a1, b1, c1], [a1, b0, c1]],
          'pb': [[a0, b1, c0], [a1, b1, c0], [a1, b1, c1], [a0, b1, c1]],
          'pc': [[a0, b0, c1], [a1, b0, c1], [a1, b1, c1], [a0, b1, c1]],
        };
    final yb = box(l, l + bw, bw, l + bw, 0, bw)..['pc'] = [[l, bw, bw], [l + bw, bw, bw], [l + bw, l, bw], [l, l - bw, bw]];
    final zb = box(l, l + bw, l, l + bw, bw, l + bw);
    final xb = box(0, l + bw, 0, bw, 0, bw)..['pb'] = [[0, bw, 0], [l - bw, bw, 0], [l, bw, bw], [0, bw, bw]];
    final all = [for (final bx in [xb, yb, zb]) for (final k in ['pa', 'pb', 'pc']) ...bx[k]!].map(pr).toList();
    final xs = all.map((q) => q[0]), ys = all.map((q) => q[1]);
    final mx = (xs.reduce(math.min) + xs.reduce(math.max)) / 2, my = (ys.reduce(math.min) + ys.reduce(math.max)) / 2;
    final ox = w / 2, oy = h / 2;
    Offset s2(List<double> q) {
      final v = pr(q);
      return Offset(ox + (v[1] - my) * sc, oy - (v[0] - mx) * sc);
    }

    _tb = Offset(ox, oy);
    _tbR = sc * .75;
    cx.drawRect(Rect.fromLTWH(ox - sc * 1.2, oy - sc * 1.2, sc * 2.4, sc * 2.4),
        Paint()..shader = radial(Offset(ox, oy), sc * 1.15, const [0, .7, 1], [rgb(_p('a'), .92), rgb(_p('a'), .7), rgb(_p('a'), 0)]));
    void face(List<List<double>> pts, Rgb col) {
      final path = Path()..addPolygon(pts.map(s2).toList(), true);
      cx.drawPath(path, fill(rgb(col)));
      cx.drawPath(path, stroke(rgb(_p('ln'), .8), 1.2));
    }

    for (final bx in [yb, zb, xb]) {
      face(bx['pa']!, _p('side'));
      face(bx['pb']!, _p('dark'));
      face(bx['pc']!, _p('top'));
    }
    final axis = f.p('axis'), dir = axis < .42 ? -1 : axis > .58 ? 1 : 0, iv = 3.5 + f.p('slow') * 5;
    final fr = dir != 0 ? math.min(1.0, (f.audioNow - s.escShT) / iv) * dir : 0.0;
    final u = jsMod(jsMod(((s.escSd - dir) + fr) / 7, 1) + 1, 1), seg = (u * 3).floor(), k = u * 3 - seg;
    final q = seg == 0 ? [bw / 2 + k * l, bw / 2, bw] : seg == 1 ? [l + bw / 2, bw / 2 + k * l, bw] : [l + bw, l + bw / 2, bw + k * l];
    final dv = s2(q);
    glow(cx, dv, 16, rgb(_p('acc'), .85), rgb(_p('acc'), 0));
    cx.drawCircle(dv, 2.6, fill(const Color(0xFFFFFFFF)));
    overlays(cx, size, t, _p('a'), f.p('fog'), false, s.age, particles.blobs, rm, _random);
  }

  @override
  SceneTap? hitTest(Offset p) => (p - _tb).distance < _tbR ? const TapFlip() : null;
}
