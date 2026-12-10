// JavaScript-compatible helpers for the scene ports (ARCHITECTURE §6): Dart's % is Euclidean,
// JS % keeps the sign of the dividend; Math.round rounds half up.

import 'dart:math' as math;

/// The JS `%` operator.
double jsMod(double a, double b) => a.remainder(b);

/// Math.round.
double jsRound(double x) => (x + 0.5).floorToDouble();

/// sm(a,b,x) (L259): smoothstep.
double sm(double a, double b, double x) {
  final u = math.min(1.0, math.max(0.0, (x - a) / (b - a)));
  return u * u * (3 - 2 * u);
}

/// speed() (L260).
double speedOf(double slow) => 1.6 * math.pow(.28, slow);

/// fmt(s) (L822): m:ss.
String fmtTime(double seconds) {
  final s = math.max(0, seconds.floor());
  return '${s ~/ 60}:${(s % 60).toString().padLeft(2, '0')}';
}
