// drawGarden() (L1084-L1122): raked gravel around stones, ripples in the rake when a stone
// sounds, the basin and its drips, the shishi-odoshi, moss slowly covering everything, falling
// maple leaves and dusk at the end of the session.

import 'dart:math' as math;
import 'dart:typed_data';
import 'dart:ui';

import 'package:altrove_engine/altrove_engine.dart';

import '../core/rng.dart';
import '../gen/ref_tables.g.dart';
import 'paint_util.dart';
import 'scene.dart';

class _MossDot {
  _MossDot(this.si, this.a, this.rf, this.x, this.y, this.th, this.sh, this.sz);
  final int si, sh;
  final double a, rf, x, y, th, sz;
}

class _Drip {
  _Drip(this.t0, this.a, this.r);
  final double t0, a, r;
}

class _Leaf {
  _Leaf(this.x0, this.y0, this.t0, this.rot, this.sz, this.c);
  final double x0, y0, t0, rot, sz, c;
}

class _RainRing {
  _RainRing(this.x, this.y, this.t0);
  final double x, y, t0;
}

class GardenScene extends Scene {
  GardenScene(this.particles);

  final SceneParticles particles;
  final List<double> _flash = List.filled(altMaxOrbs, 0);
  final List<EngineEvent> _pending = [];
  final List<_Drip> _drips = [];
  final List<_Leaf> _leaves = [];
  final List<_RainRing> _rain = [];
  final List<double> _bamCl = [0, 0];
  final List<Offset> _pos = List.filled(altMaxOrbs, const Offset(-99, -99));
  final math.Random _random = math.Random();
  int _orbs = 0;

  // mossDots (L1085): rng(31)
  static final List<_MossDot> _moss = () {
    final r = Rng(31);
    return List.generate(1500, (i) {
      final a = r() * math.pi * 2, rf = .5 + r() * .8, x = r(), y = r(), th = r(), sh = r() < .5 ? 0 : 1, sz = 1.8 + r() * 1.6;
      return _MossDot(i < 950 ? i % 5 : -1, a, rf, x, y, th, sh, sz);
    });
  }();

  static Rgb _c(String k, double x) => mix(palettes['GD']![k]!, palettes['GW']![k]!, x);

  // nz(i, j) (L1084)
  static double _nz(int i, int j) {
    final v = math.sin(i * 12.9898 + j * 78.233) * 43758.5453;
    return v - v.floorToDouble();
  }

  @override
  bool get isLight => true;

  @override
  Color accent(EngineSnapshot s) => rgb(_c('moss', s.params[0]));

  @override
  void reset() {
    _pending.clear();
    _drips.clear();
  }

  @override
  void onEvent(EngineEvent e) {
    switch (e.type) {
      case AltEv.flash:
        _pending.add(e);
      case AltEv.drip:
        _drips.add(_Drip(e.time, e.x, e.y));
      case AltEv.leaf:
        _leaves.add(_Leaf(e.x, e.y, e.time, e.z, e.w, e.u));
      case AltEv.bam:
        if (e.a >= 0 && e.a < 2) _bamCl[e.a] = 1;
    }
  }

  // leafPath(px, py, sc, rot) (L1086)
  static Path _leafPath(double px, double py, double sc, double rot) {
    final path = Path();
    var first = true;
    void p(double a, double r) {
      final x = px + math.cos(a) * r * sc, y = py + math.sin(a) * r * sc;
      first ? path.moveTo(x, y) : path.lineTo(x, y);
      first = false;
    }

    for (var j = 0; j < 5; j++) {
      final b = rot + j * math.pi * 2 / 5, l = j == 2 || j == 3 ? .75 : 1.0;
      p(b - .63, .28);
      p(b - .3, .62 * l);
      p(b - .16, .55 * l);
      p(b, 1.05 * l);
      p(b + .16, .55 * l);
      p(b + .3, .62 * l);
    }
    return path..close();
  }

  @override
  void paint(Canvas cx, Size size, SceneFrame f) {
    final s = f.snap, w = size.width, h = size.height, t = f.t, tw = f.audioNow, rm = f.reducedMotion;
    final x = f.p('axis'), u0 = math.min(w, h), sp = math.max(7.0, u0 / 80), bx = w * .86, by = h * .8, br = u0 * .055;
    _pending.removeWhere((e) {
      if (e.time > tw) return false;
      if (e.a >= 0 && e.a < altMaxOrbs) _flash[e.a] = 1;
      return true;
    });
    cx.drawRect(Offset.zero & size, fill(rgb(_c('g', x))));
    _orbs = s.orbs.length;
    final st = [
      for (var i = 0; i < _orbs; i++) (x: s.orbs[i].bx * w, y: s.orbs[i].bp * h, r: u0 * .045 * s.orbs[i].sr, i: i),
    ];
    for (final q in st) {
      _pos[q.i] = Offset(q.x, q.y);
    }
    // the raked lines, kept out of the stones' and the basin's circles (evenodd clip)
    cx.save();
    final clip = Path()
      ..fillType = PathFillType.evenOdd
      ..addRect(Offset.zero & size);
    for (final q in st) {
      clip.addOval(Rect.fromCircle(center: Offset(q.x, q.y), radius: q.r + 5.4 * sp));
    }
    clip.addOval(Rect.fromCircle(center: Offset(bx, by), radius: br * 2.5));
    cx.clipPath(clip);
    final rake = Path();
    for (var y = sp / 2; y < h; y += sp) {
      for (var xx = 0.0; xx <= w + 14; xx += 14) {
        final yy = y + math.sin(xx * .012 + y * .07) * 1.1;
        xx == 0 ? rake.moveTo(xx, yy) : rake.lineTo(xx, yy);
      }
    }
    cx.drawPath(rake, stroke(rgb(_c('ln', x), .6), 1.1));
    cx.restore();
    for (final q in st) {
      _flash[q.i] = math.max(0, _flash[q.i] - f.fdt * .33);
      final fl = _flash[q.i];
      for (var k = 1; k <= 5; k++) {
        final wv = fl > 0 ? math.exp(-math.pow(k - (1 - fl) * 7, 2) / 1.4) * fl : 0.0;
        cx.drawCircle(Offset(q.x, q.y), q.r + k * sp, stroke(rgb(mix(_c('ln', x), const [255, 255, 255], wv * .7), .6 + wv * .4), 1.1 + wv * 1.4));
      }
    }
    for (var k = 1; k <= 3; k++) {
      cx.drawCircle(Offset(bx, by), br * 1.45 + k * sp * .95, stroke(rgb(_c('ln', x), .6), 1.1));
    }
    for (final q in st) {
      final pts = [
        for (var j = 0; j < 10; j++)
          () {
            final a = j / 10 * math.pi * 2, rr = q.r * (.8 + .25 * _nz(q.i + 1, j));
            return Offset(q.x + math.cos(a) * rr, q.y + math.sin(a) * rr * .85);
          }(),
      ];
      cx.drawPath(Path()..addPolygon([for (final p in pts) p.translate(q.r * .22, q.r * .3)], true), fill(const Color.fromRGBO(30, 26, 20, .18)));
      final stone = Path()..addPolygon(pts, true);
      final paint = Paint()
        ..shader = Gradient.radial(Offset(q.x, q.y), q.r * 1.1, [rgb(_c('st2', x)), rgb(_c('st', x))], const [0, 1], TileMode.clamp, null,
            Offset(q.x - q.r * .35, q.y - q.r * .4), q.r * .1);
      if (s.orbs[q.i].muted) paint.color = const Color.fromRGBO(0, 0, 0, .45);
      cx.drawPath(stone, paint);
    }
    cx.drawCircle(Offset(bx, by), br * 1.35, fill(rgb(_c('st', x))));
    cx.drawCircle(
        Offset(bx, by),
        br * .8,
        Paint()
          ..shader = Gradient.radial(Offset(bx, by), br * .8, [rgb(mix(_c('wat', x), const [200, 210, 210], .25)), rgb(_c('wat', x))], const [0, 1],
              TileMode.clamp, null, Offset(bx - br * .2, by - br * .2), 0));
    _drips.removeWhere((d) => tw - d.t0 >= 2.5);
    for (final d in _drips) {
      final k = (tw - d.t0) / 2.5;
      if (k < 0 || k > 1) continue;
      final px = bx + math.cos(d.a) * d.r * br * .35, py = by + math.sin(d.a) * d.r * br * .35;
      cx.drawCircle(Offset(px, py), 2 + k * br * .45, stroke(Color.fromRGBO(230, 240, 240, (1 - k) * .6), 1));
    }
    for (var i = 0; i < 2; i++) {
      _bamCl[i] = math.max(0, _bamCl[i] - f.fdt * 2);
      final px = bx - br * (1.6 + i * .7), py = by - br * (1.3 + i * .15), l = u0 * .075;
      final a0 = math.atan2(by - py, bx - px) - .6 + s.bamPh[i] * .5 + _bamCl[i] * .15, dx = math.cos(a0), dy = math.sin(a0);
      cx.drawLine(Offset(px, py), Offset(px, py + u0 * .02), stroke(const Color.fromRGBO(40, 34, 26, .6), 3));
      cx.drawLine(Offset(px - dx * l * .45, py - dy * l * .45), Offset(px + dx * l * .55, py + dy * l * .55),
          stroke(rgb(_c('bam', x)), math.max(4, u0 * .013))..strokeCap = StrokeCap.round);
      cx.drawCircle(Offset(px + dx * l * .1, py + dy * l * .1), 1.8, fill(const Color.fromRGBO(60, 52, 30, .5)));
    }
    // moss: dots that cover stones and the edges as the session goes on
    final cov = math.min(1.0, .18 + .42 * x + .4 * math.min(1.0, s.mossT / ((s.session != 0 ? s.session : 60) * 60)));
    final mc = [_c('moss', x), _c('moss2', x)];
    for (var c = 0; c < 2; c++) {
      final v = <double>[];
      for (final d in _moss) {
        if (d.sh != c || d.th > cov) continue;
        double px, py;
        if (d.si >= 0) {
          if (d.si >= st.length) continue;
          final q = st[d.si];
          px = q.x + math.cos(d.a) * q.r * d.rf;
          py = q.y + math.sin(d.a) * q.r * d.rf * .85;
        } else if (d.x < .5) {
          px = d.x * 2 * w;
          py = h - d.y * d.y * h * .13;
        } else {
          px = d.y * d.y * w * .09;
          py = (d.x - .5) * 2 * h;
        }
        final z = d.sz;
        v.addAll([px, py, px + z, py, px + z, py + z, px, py, px + z, py + z, px, py + z]);
      }
      if (v.isNotEmpty) cx.drawVertices(Vertices.raw(VertexMode.triangles, Float32List.fromList(v)), BlendMode.srcOver, fill(rgb(mc[c], .9)));
    }
    final rain = f.p('rain');
    if (rain > .02 && !rm) {
      var nn = rain * f.fdt * 30;
      while (nn > 0) {
        if (_random.nextDouble() < nn) _rain.add(_RainRing(_random.nextDouble() * w, _random.nextDouble() * h, t));
        nn -= 1;
      }
    }
    _rain.removeWhere((r) => t - r.t0 >= .9);
    if (_rain.length > 150) _rain.removeRange(0, _rain.length - 150);
    for (final r in _rain) {
      final k = (t - r.t0) / .9;
      cx.drawCircle(Offset(r.x, r.y), 1 + k * 9, stroke(rgb(_c('ln', x), (1 - k) * .5), 1));
    }
    _leaves.removeWhere((l) => tw - l.t0 >= 110);
    final wind = f.p('wind');
    for (final l in _leaves) {
      final age = tw - l.t0, k = math.min(1.0, age / 7);
      final fade = (age > 100 ? math.max(0.0, 1 - (age - 100) / 10) : 1.0) * (k < .12 ? k / .12 : 1);
      final px = l.x0 * w - (1 - k) * (40 + wind * 90) + math.sin(k * 5 + l.rot) * 12 * (1 - k), py = l.y0 * h - (1 - k) * 30;
      final sc = u0 * .024 * l.sz * (1 + .6 * (1 - k)), rot = l.rot + k * 2.5, off = (1 - k) * 18 + 2;
      cx.drawPath(_leafPath(px + off, py + off, sc, rot), fill(Color.fromRGBO(30, 26, 20, fade * .18)));
      cx.drawPath(_leafPath(px, py, sc, rot), fill(rgb(mix(const [186, 48, 36], const [222, 120, 44], l.c), fade)));
      cx.drawLine(Offset(px, py), Offset(px + math.cos(rot + math.pi) * sc * 1.3, py + math.sin(rot + math.pi) * sc * 1.3),
          stroke(Color.fromRGBO(90, 30, 20, .5 * fade), 1));
    }
    final u = s.session != 0 && (s.playing || s.ended) ? s.elapsed / (s.session * 60) : 0.0;
    final dusk = u > .7 ? math.min(1.0, (u - .7) / .3) : 0.0;
    if (dusk > 0) cx.drawRect(Offset.zero & size, fill(Color.fromRGBO(26, 30, 52, dusk * .42)));
    overlays(cx, size, t, _c('g', x), f.p('fog'), false, s.age, particles.blobs, rm, _random);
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
