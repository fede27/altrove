// Seed words, normalised exactly as the reference does before hashing:
// (P.seed||'sogno').trim().toLowerCase()  (L273).

import 'rng.dart';

/// JavaScript String.prototype.trim(): WhiteSpace and LineTerminator code points.
String jsTrim(String s) {
  bool ws(int c) =>
      c == 0x09 || c == 0x0A || c == 0x0B || c == 0x0C || c == 0x0D || c == 0x20 || c == 0xA0 ||
      c == 0x1680 || (c >= 0x2000 && c <= 0x200A) || c == 0x2028 || c == 0x2029 || c == 0x202F ||
      c == 0x205F || c == 0x3000 || c == 0xFEFF;
  var start = 0, end = s.length;
  while (start < end && ws(s.codeUnitAt(start))) {
    start++;
  }
  while (end > start && ws(s.codeUnitAt(end - 1))) {
    end--;
  }
  return s.substring(start, end);
}

/// JavaScript String.prototype.toLowerCase() (default Unicode mapping, no locale).
/// Dart's toLowerCase agrees except for two special casings JS applies:
/// U+0130 maps to "i" + U+0307, and capital sigma becomes final sigma at the end of a word.
String jsToLowerCase(String s) {
  final out = StringBuffer();
  final runes = s.runes.toList();
  bool cased(int r) => _letter.hasMatch(String.fromCharCode(r));
  for (var i = 0; i < runes.length; i++) {
    final r = runes[i];
    if (r == 0x130) {
      out.write('i̇');
    } else if (r == 0x3A3) {
      final before = i > 0 && cased(runes[i - 1]);
      final after = i + 1 < runes.length && cased(runes[i + 1]);
      out.write(before && !after ? 'ς' : 'σ');
    } else {
      out.write(String.fromCharCode(r).toLowerCase());
    }
  }
  return out.toString();
}

/// The normalised word that dream() hashes.
String normalizeSeed(String? seed) {
  final s = (seed == null || seed.isEmpty) ? 'sogno' : seed;
  return jsToLowerCase(jsTrim(s));
}

/// hash of the normalised seed: the base of every dream (offsets +7, +11, +23, +41, +53).
int seedHash(String? seed) => hash(normalizeSeed(seed));

/// Letters of a word as code points, with the \p{L} flag, for Solaris' guestPlan() (L573).
final RegExp _letter = RegExp(r'\p{L}', unicode: true);
List<(int codePoint, bool isLetter)> seedLetters(String word) => [
      for (final r in word.runes) (r, _letter.hasMatch(String.fromCharCode(r))),
    ];
