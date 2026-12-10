// drawLofi() (L1154-L1200): the lamp goes out as depth grows; the moon in the window breathes
// with the music, the radio's light follows the kick and then the breath, the tea cools down.

import 'dart:math' as math;
import 'dart:ui';

import 'package:altrove_engine/altrove_engine.dart';

import '../core/js_math.dart';
import '../gen/ref_tables.g.dart';
import 'paint_util.dart';
import 'scene.dart';

class LofiScene extends Scene {
  LofiScene(this.particles);

  final SceneParticles particles;
  final List<EngineEvent> _vq = [];
  final math.Random _random = math.Random();
  double _kf = 0, _cf = 0, _hf = 0, _lbv = 0;

  static Rgb _c(String k, double d) => mix(palettes['LD']![k]!, palettes['LN']![k]!, math.pow(d, .8).toDouble());

  @override
  Color accent(EngineSnapshot s) => rgb(_c('lamp', s.params[0]));

  @override
  void reset() => _vq.clear();

  @override
  void onEvent(EngineEvent e) {
    if (e.type == AltEv.lofi) {
      _vq.add(e);
      if (_vq.length > 400) _vq.removeRange(0, 200);
    }
  }

  @override
  void paint(Canvas cx, Size size, SceneFrame f) {
    final s = f.snap, w = size.width, h = size.height, t = f.t, now = f.audioNow, rm = f.reducedMotion;
    final d = f.p('axis'), u0 = math.min(w, h);
    _vq.removeWhere((e) {
      if (e.time > now) return false;
      if (e.a == 0) {
        _kf = math.max(_kf, e.x);
      } else if (e.a == 1) {
        _cf = math.max(_cf, e.x);
      } else {
        _hf = math.max(_hf, e.x);
      }
      return true;
    });
    _kf *= math.exp(-f.fdt * 7);
    _cf *= math.exp(-f.fdt * 1.2);
    _hf *= math.exp(-f.fdt * 12);
    var bv = 0.0;
    if (s.playing && s.loBdur != 0 && now >= s.loBt0 && now <= s.loBt0 + s.loBdur) {
      final u = (now - s.loBt0) / s.loBdur;
      bv = (u < .45 ? u / .45 : 1 - (u - .45) / .55) * s.loBa;
    }
    _lbv += (bv - _lbv) * math.min(1.0, f.fdt * 4);
    bv = _lbv;
    final port = w < h * .95;
    cx.drawRect(Offset.zero & size, Paint()..shader = linear(Offset.zero, Offset(0, h), const [0, 1], [rgb(_c('w0', d)), rgb(_c('w1', d))]));
    final wx = port ? w * .16 : w * .5, wy = port ? h * .07 : h * .1, ww = port ? w * .68 : w * .38, wh = port ? h * .42 : h * .5;
    final deskY = port ? h * .74 : h * .76;
    // the window
    final win = Rect.fromLTWH(wx, wy, ww, wh);
    cx.save();
    cx.clipRect(win);
    cx.drawRect(win, Paint()..shader = linear(Offset(0, wy), Offset(0, wy + wh), const [0, 1], [rgb(_c('s0', d)), rgb(_c('s1', d))]));
    final mxp = wx + ww * .74, myp = wy + wh * .24, mr = wh * (.05 + .025 * bv), mc = _c('moon', d);
    cx.drawRect(win, Paint()..shader = radial(Offset(mxp, myp), mr * 5, const [0, 1], [rgb(mc, .14 + .32 * d * (.45 + .55 * bv)), rgb(mc, 0)]));
    cx.drawCircle(Offset(mxp, myp), mr, fill(rgb(mc, .45 + .3 * bv - .1 * d)));
    final bld = fill(rgb(_c('bld', d)));
    for (final b in particles.buildings) {
      cx.drawRect(Rect.fromLTWH(wx + b.x * ww, wy + wh * (1 - b.h), b.w * ww, b.h * wh), bld);
    }
    final cityA = 1 - .8 * d;
    for (final b in particles.lights) {
      final bx = wx + b.x * ww, by = wy + b.y * wh, br = b.r * ww * 1.5;
      final col = b.c == 1 ? const [255, 128, 160] : const [255, 180, 112];
      final a = math.max(0.0, (.3 + .18 * (rm ? 0 : math.sin(t * b.tw + b.ph))) * cityA + _cf * .1 * (1 - d));
      glow(cx, Offset(bx, by), br, rgb(col, a), rgb(col, 0));
    }
    final nR = (f.p('rain') * 160).floor();
    final rainPath = Path();
    for (var i = 0; i < nR; i++) {
      final r = particles.rain[i % particles.rain.length];
      final rx = wx + r.x * ww, ry = wy + jsMod(r.y + (rm ? 0 : t * (.18 + .25 * r.s)), 1) * wh, l = 5 + r.l * 16;
      rainPath
        ..moveTo(rx, ry)
        ..lineTo(rx - l * .12, ry + l);
    }
    cx.drawPath(rainPath, stroke(rgb(const [205, 212, 235], .16 * (1 - .45 * d)), 1));
    cx.restore();
    final frame = rgb(_c('fr', d));
    cx.drawRect(win, stroke(frame, math.max(5, w * .008)));
    cx.drawLine(Offset(wx + ww / 2, wy), Offset(wx + ww / 2, wy + wh), stroke(frame, math.max(5, w * .008)));
    cx.drawLine(Offset(wx, wy + wh * .42), Offset(wx + ww, wy + wh * .42), stroke(frame, math.max(5, w * .008)));
    cx.drawRect(Rect.fromLTWH(wx - ww * .04, wy + wh, ww * 1.08, math.max(6, h * .014)), fill(frame));
    // lamp light, desk
    final lampI = math.pow(math.max(0.0, 1 - d / .86), 1.2) * (1 + .07 * _kf), lc = _c('lamp', d);
    final lx = port ? w * .14 : w * .13, bx = lx + (port ? w * .12 : w * .085), by = deskY - h * .2;
    if (lampI > 0) {
      cx.drawRect(
          Offset.zero & size,
          Paint()
            ..shader = radial(Offset(bx, by + h * .03), math.max(w, h) * .6, const [0, .35, 1], [rgb(lc, .42 * lampI), rgb(lc, .12 * lampI), rgb(lc, 0)]));
    }
    cx.drawRect(Rect.fromLTWH(0, deskY, w, h - deskY), fill(rgb(_c('desk', d))));
    cx.drawRect(Rect.fromLTWH(0, deskY, w, 2), fill(rgb(lc, .22 * lampI)));
    if (lampI > 0) {
      cx.save();
      cx.translate(bx, deskY + h * .035);
      cx.scale(1, .25);
      cx.drawCircle(Offset.zero, u0 * .4, Paint()..shader = radial(Offset.zero, u0 * .4, const [0, 1], [rgb(lc, .35 * lampI), rgb(lc, 0)]));
      cx.restore();
    }
    final body = rgb(_c('body', d));
    cx.drawOval(Rect.fromCenter(center: Offset(lx, deskY), width: u0 * .12, height: u0 * .028), fill(body));
    cx.drawPath(
        Path()
          ..moveTo(lx, deskY)
          ..lineTo(lx + u0 * .02, deskY - h * .15)
          ..lineTo(bx - u0 * .03, by - u0 * .02),
        stroke(body, math.max(3, u0 * .009))
          ..strokeCap = StrokeCap.round
          ..strokeJoin = StrokeJoin.round);
    cx.save();
    cx.translate(bx, by);
    cx.rotate(.35);
    cx.drawPath(
        Path()
          ..moveTo(-u0 * .025, -u0 * .05)
          ..lineTo(u0 * .025, -u0 * .05)
          ..lineTo(u0 * .06, u0 * .02)
          ..lineTo(-u0 * .06, u0 * .02)
          ..close(),
        fill(body));
    if (lampI > 0) {
      cx.drawOval(Rect.fromCenter(center: Offset(0, u0 * .02), width: u0 * .11, height: u0 * .02), fill(rgb(lc, .9 * math.min(1.0, lampI))));
    }
    cx.restore();
    // radio: its light follows the kick, then the breath
    final rx = port ? w * .42 : w * .4, rw = u0 * .15, rh = u0 * .08;
    cx.drawRect(Rect.fromLTWH(rx, deskY - rh, rw, rh), fill(body));
    final dial = rgb(lc, .12 + .25 * lampI);
    cx.drawCircle(Offset(rx + rw * .32, deskY - rh * .5), rh * .3, stroke(dial, 1.5));
    cx.drawRect(Rect.fromLTWH(rx + rw * .6, deskY - rh * .62, rw * .3, 1.5), fill(dial));
    final led = math.min(1.0, .12 + _kf * .85 * (1 - d) + bv * .7), lx2 = rx + rw * .86, ly2 = deskY - rh * .25;
    glow(cx, Offset(lx2, ly2), u0 * .03, rgb(const [255, 96, 80], .5 * led), rgb(const [255, 96, 80], 0));
    cx.drawCircle(Offset(lx2, ly2), math.max(1.6, u0 * .004), fill(rgb(const [255, 110, 90], .25 + .75 * led)));
    // mug: the tea cools down as you go deeper
    final mx = port ? w * .78 : w * .7, mw = u0 * .05, mh = u0 * .065, mug = rgb(_c('mug', d));
    cx.drawRect(Rect.fromLTWH(mx, deskY - mh, mw, mh), fill(mug));
    cx.drawArc(Rect.fromCircle(center: Offset(mx + mw, deskY - mh * .55), radius: mh * .22), -1.3, 2.6, false, stroke(mug, math.max(2, u0 * .009)));
    final sa = .24 * (1 - sm(.25, .8, d));
    if (sa > .005) {
      for (var j = 0; j < 2; j++) {
        final path = Path();
        for (var k = 0; k <= 24; k++) {
          final yy = k / 24, y = deskY - mh - 4 - yy * u0 * .14;
          final xx = mx + mw * (.32 + .36 * j) + math.sin(yy * 6 + (rm ? 0 : t * (1.1 + j * .3)) + j * 2) * (2 + yy * u0 * .02) * (1 + _hf * .35);
          k == 0 ? path.moveTo(xx, y) : path.lineTo(xx, y);
        }
        cx.drawPath(path, stroke(rgb(const [235, 225, 220], sa), 1.5));
      }
    }
    overlays(cx, size, t, _c('fog', d), f.p('fog') * .55, false, s.age, particles.blobs, rm, _random);
    final dk = .5 * sm(.35, 1, d);
    if (dk > 0) cx.drawRect(Offset.zero & size, fill(Color.fromRGBO(0, 0, 0, dk)));
  }

  /// Anywhere on the scene: pause or resume the descent (L1211).
  @override
  SceneTap? hitTest(Offset p) => const TapHold();
}
