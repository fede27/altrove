// Canvas 2D helpers for the scene ports (ARCHITECTURE §8.2): mix()/rgb() of the reference (L944),
// seeded particles (L949, L1085, L1152) and the shared overlays() (L950-L957).

import 'dart:math' as math;
import 'dart:typed_data';
import 'dart:ui' as ui;

import 'package:flutter/rendering.dart';

import '../core/js_math.dart';
import '../core/rng.dart';

typedef Rgb = List<int>;

/// mix(a, b, t): componentwise, rounded like Math.round.
Rgb mix(Rgb a, Rgb b, double t) => [for (var i = 0; i < 3; i++) jsRound(a[i] + (b[i] - a[i]) * t).toInt()];

/// rgb(c, a) as a Flutter colour.
Color rgb(Rgb c, [double a = 1]) => Color.fromRGBO(c[0], c[1], c[2], a.clamp(0.0, 1.0));

Paint fill(Color c) => Paint()..color = c;

Paint stroke(Color c, double width) => Paint()
  ..color = c
  ..style = PaintingStyle.stroke
  ..strokeWidth = width;

/// cx.createRadialGradient(x, y, 0, x, y, r) with stops, as a shader.
Shader radial(Offset c, double r, List<double> stops, List<Color> colors) =>
    ui.Gradient.radial(c, math.max(r, 1e-3), colors, stops);

Shader linear(Offset a, Offset b, List<double> stops, List<Color> colors) => ui.Gradient.linear(a, b, colors, stops);

class RainDrop {
  RainDrop(this.x, this.y, this.l, this.s);
  final double x, y, l, s;
}

class Blob {
  Blob(this.x, this.y, this.r, this.s);
  final double x, y, r, s;
}

/// Particles drawn from rng(7) in the reference's order: rain (240) then blobs (6); the lo-fi
/// window lights and buildings continue the same stream later (L1152).
class LofiLight {
  LofiLight(this.x, this.y, this.r, this.c, this.tw, this.ph);
  final double x, y, r, tw, ph;
  final int c;
}

class LofiBuilding {
  LofiBuilding(this.x, this.w, this.h);
  final double x, w, h;
}

class SceneParticles {
  SceneParticles._(this.rain, this.blobs, this.lights, this.buildings);

  factory SceneParticles() {
    final sr = Rng(7);
    final rain = List.generate(240, (_) {
      final x = sr(), y = sr(), l = sr(), s = .6 + sr() * .8;
      return RainDrop(x, y, l, s);
    });
    final blobs = List.generate(6, (_) {
      final x = sr(), y = .3 + sr() * .6, r = .25 + sr() * .3, s = .004 + sr() * .008;
      return Blob(x, y, r, s);
    });
    // the lo-fi window continues the same stream (L1152): city lights, then buildings
    final lights = List.generate(16, (_) {
      final x = sr(), y = .62 + sr() * .34, r = .02 + sr() * .04, c = sr() < .6 ? 0 : 1, tw = .3 + sr() * .9, ph = sr() * 6;
      return LofiLight(x, y, r, c, tw, ph);
    });
    final buildings = List.generate(9, (i) {
      final w = .08 + sr() * .06, h = .12 + sr() * .3;
      return LofiBuilding(i / 9, w, h);
    });
    return SceneParticles._(rain, blobs, lights, buildings);
  }

  final List<RainDrop> rain;
  final List<Blob> blobs;
  final List<LofiLight> lights;
  final List<LofiBuilding> buildings;
}

/// setLineDash([on, off]) on an oval, batched into one path.
void dashedOval(Canvas cx, Rect oval, Paint paint, double on, double off) {
  final dashes = Path();
  for (final m in (Path()..addOval(oval)).computeMetrics()) {
    for (var d = 0.0; d < m.length; d += on + off) {
      dashes.addPath(m.extractPath(d, math.min(d + on, m.length)), Offset.zero);
    }
  }
  cx.drawPath(dashes, paint);
}

/// cx.ellipse(x, y, rx, ry, 0, a0, a1) stroked: an arc of an axis-aligned ellipse.
void ellipseArc(Canvas cx, Offset c, double rx, double ry, double a0, double sweep, Paint paint) {
  cx.drawArc(Rect.fromCenter(center: c, width: rx * 2, height: ry * 2), a0, sweep, false, paint);
}

/// A radial-gradient square: fillRect(x-r, y-r, 2r, 2r) with a gradient from c0 to transparent c1.
void glow(Canvas cx, Offset c, double r, Color c0, Color c1) {
  if (r <= 0) return;
  cx.drawRect(Rect.fromCircle(center: c, radius: r), Paint()..shader = radial(c, r, const [0, 1], [c0, c1]));
}

/// overlays(t, fc, fog, lowOnly) (L950-L957): fog wash, drifting fog blobs, tape wear (sepia,
/// grain, scratches) and the vignette.
void overlays(Canvas cx, Size size, double t, Rgb fc, double fog, bool lowOnly, double age,
    List<Blob> blobs, bool reducedMotion, math.Random random) {
  final w = size.width, h = size.height;
  cx.drawRect(Offset.zero & size, fill(rgb(fc, fog * (lowOnly ? .3 : .4))));
  for (final b in blobs) {
    final bx = (jsMod(b.x + (reducedMotion ? 0 : t * b.s), 1.4) - .2) * w;
    final by = (lowOnly ? .4 + b.y * .55 : b.y) * h;
    final br = b.r * math.max(w, h);
    cx.drawRect(Rect.fromLTWH(bx - br, by - br, br * 2, br * 2),
        Paint()..shader = radial(Offset(bx, by), br, const [0, 1], [rgb(fc, fog * .28), rgb(fc, 0)]));
  }
  if (age > .03) {
    cx.drawRect(Offset.zero & size, fill(Color.fromRGBO(120, 92, 62, age * .15)));
    if (!reducedMotion) {
      final n = (age * 420).floor();
      final light = <double>[], dark = <double>[];
      for (var i = 0; i < n; i++) {
        final white = random.nextDouble() < .5;
        final x = random.nextDouble() * w, y = random.nextDouble() * h;
        (white ? light : dark).addAll([x, y, x + 1.2, y, x + 1.2, y + 1.2, x, y, x + 1.2, y + 1.2, x, y + 1.2]);
      }
      _rects(cx, light, const Color.fromRGBO(255, 255, 255, .12));
      _rects(cx, dark, const Color.fromRGBO(0, 0, 0, .14));
      if (random.nextDouble() < age * .025) {
        final y = random.nextDouble() * h;
        cx.drawRect(Rect.fromLTWH(0, y, w, 2 + random.nextDouble() * 6), fill(const Color.fromRGBO(255, 255, 255, .06)));
      }
    }
  }
  final c = Offset(w / 2, h / 2);
  final r0 = math.min(w, h) * .3, r1 = math.max(w, h) * .8;
  cx.drawRect(
      Offset.zero & size,
      Paint()
        ..shader = ui.Gradient.radial(c, r1, const [Color.fromRGBO(0, 0, 0, 0), Color.fromRGBO(0, 0, 0, .35)],
            [r0 / r1, 1], TileMode.clamp));
}

void _rects(Canvas cx, List<double> tris, Color color) {
  if (tris.isEmpty) return;
  cx.drawVertices(ui.Vertices.raw(VertexMode.triangles, Float32List.fromList(tris)), BlendMode.srcOver, fill(color));
}
