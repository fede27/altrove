// Bit-exact ports of the reference hash() and rng() (L255-L256).
// Used by the scenes (rng(7), rng(31) particles) and verified against golden data.

const int _mask32 = 0xFFFFFFFF;

/// Math.imul on unsigned 32-bit inputs; the native 64-bit product wraps, the low 32 bits are exact.
int _imul(int a, int b) => (a * b) & _mask32;

/// ToUint32 of an integral number (seeds such as hash(...)+53 may exceed 2^32).
int toUint32(num v) {
  final t = v.truncate();
  return t & _mask32;
}

/// hash(str): over UTF-16 code units, exactly like charCodeAt().
int hash(String s) {
  int h = (1779033703 ^ s.length) & _mask32;
  for (final c in s.codeUnits) {
    h = _imul(h ^ c, 3432918353);
    h = ((h << 13) | (h >> 19)) & _mask32;
  }
  h = _imul(h ^ (h >> 16), 2246822507);
  h = _imul(h ^ (h >> 13), 3266489909);
  return (h ^ (h >> 16)) & _mask32;
}

/// rng(seed): mulberry32. Each call returns a double in [0, 1).
class Rng {
  Rng(num seed) : _a = toUint32(seed);

  int _a;

  double call() {
    _a = (_a + 0x6D2B79F5) & _mask32;
    int t = _imul(_a ^ (_a >> 15), 1 | _a);
    t = ((t + _imul(t ^ (t >> 7), 61 | t)) & _mask32) ^ t;
    return ((t ^ (t >> 14)) & _mask32) / 4294967296.0;
  }
}
